//! A station's address to its stream: HTTP/1.x as stations speak it (SHOUTcast's `ICY 200 OK`, titles in the audio),
//! TLS, redirects and playlists. Every wait has an end.

use std::io::{self, BufRead, BufReader, ErrorKind, Read, Write};
use std::net::TcpStream;
use std::sync::{Arc, OnceLock};
use std::time::{Duration, Instant, SystemTime};
use url::{Position, Url};

/// Redirects and playlists on the way to the stream.
const HOPS: usize = 8;
const MAX_HEAD: u64 = 16 * 1024;
const MAX_LIST: u64 = 64 * 1024;
/// Says what it is and nothing about whose.
const AGENT: &str = "internet-radio/1.0";

/// Why there is no sound.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Trouble {
    /// no name, no route, no answer, or cut off
    Net,
    /// the server is there and can't now
    Busy,
    /// not at this address (any more), or not for us
    Gone,
    /// neither MP3 nor AAC, or in pieces (HLS)
    Format,
    /// its certificate isn't good
    Tls,
    /// our clock isn't set yet, so no certificate can be judged
    Clock,
    Address,
}

impl Trouble {
    pub fn code(self) -> &'static str {
        match self {
            Trouble::Net => "net",
            Trouble::Busy => "busy",
            Trouble::Gone => "gone",
            Trouble::Format => "format",
            Trouble::Tls => "tls",
            Trouble::Clock => "clock",
            Trouble::Address => "address",
        }
    }
    /// Trying again soon won't help.
    pub fn lasting(self) -> bool {
        matches!(self, Trouble::Gone | Trouble::Format | Trouble::Tls | Trouble::Address)
    }
}

impl From<io::Error> for Trouble {
    fn from(e: io::Error) -> Trouble {
        tracing::debug!(%e, "net");
        match e.get_ref().and_then(|e| e.downcast_ref::<rustls::Error>()) {
            Some(rustls::Error::InvalidCertificate(_)) => Trouble::Tls,
            _ => Trouble::Net,
        }
    }
}

#[derive(Clone, Copy)]
pub struct Limits {
    /// an address answers
    pub connect: Duration,
    /// the next bytes come
    pub read: Duration,
}

trait Conn: Read + Write + Send {}
impl<T: Read + Write + Send> Conn for T {}

/// What follows the header.
struct Body {
    conn: BufReader<Box<dyn Conn>>,
    chunked: bool,
    left: Option<u64>, // of the chunk, or of the whole; None: until it ends
}

impl Body {
    fn chunk(&mut self) -> io::Result<()> {
        loop {
            let line = line(&mut self.conn, &mut 200)?;
            let size = line.split(';').next().unwrap_or("").trim();
            if !size.is_empty() {
                let n = u64::from_str_radix(size, 16).map_err(|_| io::Error::from(ErrorKind::InvalidData))?;
                self.left = Some(n);
                return Ok(());
            } // else: the end of the last one's line
        }
    }
}

impl Read for Body {
    /// 0: it ended.
    fn read(&mut self, b: &mut [u8]) -> io::Result<usize> {
        if self.chunked && self.left == Some(0) {
            self.chunk()?;
        }
        let most = self.left.map_or(b.len(), |l| l.min(b.len() as u64) as usize);
        let n = if most == 0 { 0 } else { self.conn.read(&mut b[..most])? };
        if let Some(l) = &mut self.left {
            *l -= n as u64;
        }
        Ok(n)
    }
}

/// A line without its end; `left`: how many bytes there may be still.
fn line(r: &mut impl BufRead, left: &mut u64) -> io::Result<String> {
    let mut l = Vec::new();
    let n = r.take(*left).read_until(b'\n', &mut l)?;
    *left -= n as u64;
    if l.last() != Some(&b'\n') {
        return Err(ErrorKind::UnexpectedEof.into());
    }
    Ok(text(&l).trim_end().to_string())
}

/// UTF-8, or what most stations have that don't say so.
fn text(b: &[u8]) -> String {
    std::str::from_utf8(b).map_or_else(|_| b.iter().map(|c| *c as char).collect(), str::to_string)
}

pub enum Piece {
    Audio(usize),
    /// empty: none
    Title(String),
}

pub struct Stream {
    body: Body,
    every: usize, // audio bytes between two titles; 0: no titles
    until: usize,
    /// what the station calls itself
    pub name: String,
}

impl Stream {
    pub fn next(&mut self, b: &mut [u8]) -> io::Result<Piece> {
        if self.every > 0 && self.until == 0 {
            self.until = self.every;
            let mut n = [0];
            self.body.read_exact(&mut n)?;
            let mut meta = vec![0; usize::from(n[0]) * 16];
            self.body.read_exact(&mut meta)?;
            if let Some(t) = title(&meta) {
                return Ok(Piece::Title(t));
            }
        }
        let most = if self.every > 0 { self.until.min(b.len()) } else { b.len() };
        match self.body.read(&mut b[..most])? {
            0 => Err(ErrorKind::UnexpectedEof.into()),
            n => {
                self.until = self.until.saturating_sub(n);
                Ok(Piece::Audio(n))
            }
        }
    }
}

/// `StreamTitle='...';`; None: nothing said.
fn title(meta: &[u8]) -> Option<String> {
    let end = meta.iter().rposition(|b| *b != 0)? + 1;
    let all = text(&meta[..end]);
    let from = all.find("StreamTitle='")? + 13;
    let t = &all[from..];
    // a title may have an apostrophe in it
    let t = &t[..t.find("';").or_else(|| t.rfind('\'')).unwrap_or(t.len())];
    if all.contains("adw_ad=") || all.contains("adId=") {
        return Some(String::new());
    }
    Some(tidy(t, 200))
}

/// One line of at most so many characters, none if it says nothing.
pub fn tidy(s: &str, most: usize) -> String {
    let s: String = s.chars().map(|c| if c.is_control() { ' ' } else { c }).collect();
    let s = s.split_whitespace().collect::<Vec<_>>().join(" ");
    let s = s.trim_matches([' ', '*', '-', '|', '~', '_']); // "*** News ***"
    if !s.chars().any(char::is_alphanumeric) {
        return String::new();
    }
    s.chars().take(most).collect::<String>().trim_end().to_string()
}

fn tls() -> Arc<rustls::ClientConfig> {
    static ONE: OnceLock<Arc<rustls::ClientConfig>> = OnceLock::new();
    ONE.get_or_init(|| {
        let roots = rustls::RootCertStore { roots: webpki_roots::TLS_SERVER_ROOTS.to_vec() };
        let provider = Arc::new(rustls::crypto::ring::default_provider());
        let c = rustls::ClientConfig::builder_with_provider(provider)
            .with_safe_default_protocol_versions()
            .expect("ring has them")
            .with_root_certificates(roots)
            .with_no_client_auth();
        Arc::new(c)
    })
    .clone()
}

fn connect(url: &Url, l: &Limits, over: &dyn Fn() -> bool) -> Result<Box<dyn Conn>, Trouble> {
    let secure = match url.scheme() {
        "http" => false,
        "https" => true,
        _ => return Err(Trouble::Address),
    };
    const SET: u64 = 1_577_836_800; // 2020
    if secure && SystemTime::now().duration_since(SystemTime::UNIX_EPOCH).is_ok_and(|t| t.as_secs() < SET) {
        return Err(Trouble::Clock);
    }
    let mut at = url.socket_addrs(|| None)?;
    at.sort_by_key(|a| a.is_ipv6()); // stable; many homes have no way out for these
    let mut why = Trouble::Net;
    for a in at.iter().take(4) {
        if over() {
            break;
        }
        let s = match TcpStream::connect_timeout(a, l.connect) {
            Ok(s) => s,
            Err(e) => {
                why = e.into();
                continue;
            }
        };
        s.set_read_timeout(Some(l.read))?;
        s.set_write_timeout(Some(l.read))?;
        if !secure {
            return Ok(Box::new(s));
        }
        let host = url.host_str().unwrap_or("").trim_matches(['[', ']']).to_string();
        let name = rustls::pki_types::ServerName::try_from(host).map_err(|_| Trouble::Address)?;
        let c = rustls::ClientConnection::new(tls(), name).map_err(|_| Trouble::Tls)?;
        return Ok(Box::new(rustls::StreamOwned::new(c, s)));
    }
    Err(why)
}

struct Answer {
    status: u16,
    location: String,
    kind: String,
    every: usize,
    name: String,
    body: Body,
}

fn ask(url: &Url, l: &Limits, over: &dyn Fn() -> bool) -> Result<Answer, Trouble> {
    let mut conn = connect(url, l, over)?;
    let host = &url[Position::BeforeHost..Position::AfterPort];
    let what = &url[Position::BeforePath..Position::AfterQuery];
    let ask = format!(
        "GET {what} HTTP/1.1\r\nHost: {host}\r\nUser-Agent: {AGENT}\r\nAccept: */*\r\nIcy-MetaData: 1\r\n\
         Connection: close\r\n\r\n"
    );
    conn.write_all(ask.as_bytes())?;
    conn.flush()?;
    let mut conn = BufReader::with_capacity(8 * 1024, conn);
    let (mut left, t) = (MAX_HEAD, Instant::now());
    let first = line(&mut conn, &mut left)?;
    let status = first.split_whitespace().nth(1).and_then(|s| s.parse().ok());
    let status = status.filter(|_| first.starts_with("HTTP/") || first.starts_with("ICY ")).ok_or(Trouble::Format)?;
    let body = Body { conn, chunked: false, left: None };
    let mut a = Answer { status, location: String::new(), kind: String::new(), every: 0, name: String::new(), body };
    loop {
        // one that dribbles is as good as none
        if over() || t.elapsed() > l.read * 2 {
            return Err(Trouble::Net);
        }
        let h = line(&mut a.body.conn, &mut left)?;
        if h.is_empty() {
            return Ok(a);
        }
        let (k, v) = h.split_once(':').unwrap_or((&h, ""));
        let v = v.trim();
        match k.trim().to_ascii_lowercase().as_str() {
            "location" => a.location = v.into(),
            "content-type" => a.kind = v.split(';').next().unwrap_or("").trim().to_ascii_lowercase(),
            "icy-metaint" => a.every = v.parse().unwrap_or(0),
            "icy-name" => a.name = tidy(v, 100),
            "transfer-encoding" if v.to_ascii_lowercase().contains("chunked") => {
                (a.body.chunked, a.body.left) = (true, Some(0));
            }
            "content-length" if !a.body.chunked => a.body.left = v.parse().ok(),
            _ => {}
        }
    }
}

/// The answer behind the redirects, and where that was.
fn follow(mut url: Url, hops: &mut usize, l: &Limits, over: &dyn Fn() -> bool) -> Result<(Url, Answer), Trouble> {
    loop {
        if *hops == 0 {
            return Err(Trouble::Gone);
        }
        *hops -= 1;
        let a = ask(&url, l, over)?;
        match a.status {
            200..=299 => return Ok((url, a)),
            300..=399 if !a.location.is_empty() => url = url.join(&a.location).map_err(|_| Trouble::Gone)?,
            408 | 429 | 500..=599 => return Err(Trouble::Busy),
            _ => return Err(Trouble::Gone),
        }
    }
}

/// The addresses in a playlist (M3U, PLS, or just lines); Format: it is one of pieces (HLS).
fn list(text: &str, at: &Url) -> Result<Vec<Url>, Trouble> {
    if text.contains("#EXT-X-") {
        return Err(Trouble::Format);
    }
    let pls = text.to_ascii_lowercase().contains("[playlist]");
    let entry = |l: &str| -> Option<Url> {
        let l = l.trim().trim_start_matches('\u{feff}');
        let l = if pls {
            l.split_once('=').filter(|(k, _)| k.trim().to_ascii_lowercase().starts_with("file"))?.1.trim()
        } else {
            l
        };
        let u = if l.is_empty() || l.starts_with(['#', '<', '[']) { None } else { at.join(l).ok() };
        u.filter(|u| matches!(u.scheme(), "http" | "https"))
    };
    Ok(text.lines().filter_map(entry).take(5).collect())
}

/// The station's stream. `over`: nobody wants it any more.
pub fn open(url: &str, l: &Limits, over: &dyn Fn() -> bool) -> Result<Stream, Trouble> {
    let url = Url::parse(url.trim()).map_err(|_| Trouble::Address)?;
    open_at(url, &mut { HOPS }, l, over)
}

fn open_at(url: Url, hops: &mut usize, l: &Limits, over: &dyn Fn() -> bool) -> Result<Stream, Trouble> {
    let (url, a) = follow(url, hops, l, over)?;
    let path = url.path().to_ascii_lowercase();
    let named = [".m3u", ".m3u8", ".pls"].iter().any(|e| path.ends_with(e));
    let listed = a.kind.contains("mpegurl") || a.kind.contains("scpls") || a.kind.contains("pls+xml");
    let audio = a.kind.starts_with("audio/") && !listed;
    if listed || named && !audio {
        let mut b = Vec::new();
        a.body.take(MAX_LIST).read_to_end(&mut b)?;
        let mut why = Trouble::Format;
        for u in list(&text(&b), &url)? {
            match open_at(u, hops, l, over) {
                Ok(s) => return Ok(s),
                Err(t) => why = t,
            }
        }
        return Err(why);
    }
    if a.kind.starts_with("text/")
        || a.kind.starts_with("image/")
        || ["ogg", "flac", "dash"].iter().any(|k| a.kind.contains(k))
    {
        return Err(Trouble::Format);
    }
    Ok(Stream { body: a.body, every: a.every, until: a.every, name: a.name })
}

/// A small document.
pub fn get(url: &str, l: &Limits, over: &dyn Fn() -> bool) -> Result<Vec<u8>, Trouble> {
    let url = Url::parse(url).map_err(|_| Trouble::Address)?;
    let (_, a) = follow(url, &mut { HOPS }, l, over)?;
    let (mut b, mut body, mut piece) = (Vec::new(), a.body, [0; 4096]);
    // chunked: its end is a chunk of nothing
    loop {
        match body.read(&mut piece)? {
            0 => return Ok(b),
            _ if b.len() as u64 > MAX_LIST => return Err(Trouble::Format),
            n => b.extend_from_slice(&piece[..n]),
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn titles() {
        let t = |s: &str| title(&[s.as_bytes(), &[0; 5]].concat());
        assert_eq!(t("StreamTitle='Don't Stop - Me';StreamUrl='';").as_deref(), Some("Don't Stop - Me"));
        assert_eq!(t("StreamTitle='cut off").as_deref(), Some("cut off"));
        assert_eq!(t("StreamTitle=' - ';").as_deref(), Some(""));
        assert_eq!(t("StreamTitle='*** News! | ';").as_deref(), Some("News!"));
        assert_eq!(t("StreamTitle='';").as_deref(), Some(""));
        assert_eq!(t("StreamTitle='Buy';adw_ad='true';").as_deref(), Some(""));
        assert_eq!(t("StreamUrl='x';"), None);
        assert_eq!(title(&[0; 16]), None);
        assert_eq!(title(b"StreamTitle='Gr\xfc\xdfe';").as_deref(), Some("Grüße"));
        assert_eq!(tidy("a\tb\n  c", 9), "a b c");
        assert_eq!(tidy("ööööö", 3), "ööö");
    }

    #[test]
    fn playlists() {
        let at = Url::parse("http://a.example/x/list.m3u").unwrap();
        let l = |t: &str| list(t, &at).map(|v| v.iter().map(Url::to_string).collect::<Vec<_>>());
        assert_eq!(
            l("\u{feff}#EXTM3U\r\n#EXTINF:-1,A\r\nhttps://b.example/s\r\nlow.mp3\r\n").unwrap(),
            ["https://b.example/s", "http://a.example/x/low.mp3"]
        );
        assert_eq!(
            l("[playlist]\nNumberOfEntries=1\nTitle1=A\nFile1=http://c.example/;\n").unwrap(),
            ["http://c.example/;"]
        );
        assert_eq!(l("#EXTM3U\n#EXT-X-VERSION:3\nseg.ts"), Err(Trouble::Format));
        assert!(l("file:///etc/passwd\n").unwrap().is_empty());
    }
}
