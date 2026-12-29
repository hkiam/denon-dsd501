//! As much HTTP/1.1 as a page on the home network needs: one request per connection, small bodies, answers of a known
//! length or an event stream. Its limits are its safety: whoever is on the network can connect.

use std::io::{Read, Write};
use std::net::IpAddr;

const HEAD_MAX: usize = 8 * 1024;
const BODY_MAX: usize = 4 * 1024;
/// The one request whose body is a file: it stays on the connection for its handler (`Upload`).
pub const UPLOAD: &str = "/api/update";

pub struct Request {
    pub method: String,
    /// without the query
    pub path: String,
    headers: Vec<(String, String)>,
    pub body: Vec<u8>,
    /// an upload's length; `body` is what of it came with the head
    pub upload: Option<u64>,
}

/// An upload's bytes, no more than were announced: what came with the head, then the connection's.
pub struct Upload<'a> {
    begun: &'a [u8],
    rest: std::io::Take<&'a mut dyn Read>,
}

impl<'a> Upload<'a> {
    pub fn new(r: &'a Request, s: &'a mut dyn Read) -> Upload<'a> {
        let rest = r.upload.unwrap_or(0).saturating_sub(r.body.len() as u64);
        Upload { begun: &r.body, rest: s.take(rest) }
    }
}

impl Read for Upload<'_> {
    fn read(&mut self, b: &mut [u8]) -> std::io::Result<usize> {
        if self.begun.is_empty() { self.rest.read(b) } else { self.begun.read(b) }
    }
}

impl Request {
    pub fn header(&self, name: &str) -> &str {
        self.headers.iter().find(|(n, _)| n.eq_ignore_ascii_case(name)).map_or("", |(_, v)| v)
    }

    pub fn cookie(&self, name: &str) -> Option<&str> {
        self.header("cookie").split(';').find_map(|c| c.trim().strip_prefix(name)?.strip_prefix('='))
    }

    /// Err: the status to answer with; 0: the connection is no use.
    pub fn read(s: &mut impl Read) -> Result<Request, u16> {
        let mut buf = Vec::new();
        let mut piece = [0u8; 1024];
        let end = loop {
            if let Some(i) = buf.windows(4).position(|w| w == b"\r\n\r\n") {
                break i;
            }
            if buf.len() > HEAD_MAX {
                return Err(431);
            }
            match s.read(&mut piece) {
                Ok(0) | Err(_) => return Err(0),
                Ok(n) => buf.extend_from_slice(&piece[..n]),
            }
        };
        let head = std::str::from_utf8(&buf[..end]).map_err(|_| 400u16)?;
        let mut lines = head.split("\r\n");
        let mut first = lines.next().unwrap_or_default().split(' ');
        let (Some(method), Some(target), Some(version)) = (first.next(), first.next(), first.next()) else {
            return Err(400);
        };
        if !version.starts_with("HTTP/1.") || !target.starts_with('/') {
            return Err(400);
        }
        let headers: Vec<(String, String)> =
            lines.filter_map(|l| l.split_once(':')).map(|(n, v)| (n.trim().into(), v.trim().into())).collect();
        let mut r = Request {
            method: method.into(),
            path: target.split('?').next().unwrap_or_default().into(),
            headers,
            body: Vec::new(),
            upload: None,
        };
        if !r.header("transfer-encoding").is_empty() {
            return Err(411);
        }
        let length = match r.header("content-length") {
            "" => 0,
            n => n.parse::<usize>().map_err(|_| 400u16)?,
        };
        if r.method == "POST" && r.path == UPLOAD {
            r.body = buf.split_off(end + 4);
            r.body.truncate(length);
            r.upload = Some(length as u64);
            return Ok(r);
        }
        if length > BODY_MAX {
            return Err(413);
        }
        let mut body = buf.split_off(end + 4);
        while body.len() < length {
            match s.read(&mut piece) {
                Ok(0) | Err(_) => return Err(0),
                Ok(n) => body.extend_from_slice(&piece[..n]),
            }
        }
        body.truncate(length);
        r.body = body;
        Ok(r)
    }
}

/// Whether a request's `Host` can only be this speaker: its address, or a name that lives on the home network. A page on
/// the internet that points its own name at the speaker's address (DNS rebinding) comes with that name.
pub fn own_host(host: &str) -> bool {
    let name = if let Some(v6) = host.strip_prefix('[') {
        return v6.split(']').next().is_some_and(|a| a.parse::<IpAddr>().is_ok());
    } else {
        host.rsplit_once(':').map_or(host, |(n, _)| n).trim_end_matches('.').to_ascii_lowercase()
    };
    const HOME: [&str; 9] =
        [".local", ".lan", ".home", ".fritz.box", ".home.arpa", ".internal", ".localdomain", ".speedport.ip", ".box"];
    !name.is_empty()
        && (name.parse::<IpAddr>().is_ok() || !name.contains('.') || HOME.iter().any(|h| name.ends_with(h)))
}

pub struct Response {
    pub status: u16,
    pub kind: &'static str,
    pub headers: Vec<(&'static str, String)>,
    pub body: Vec<u8>,
}

impl Response {
    pub fn new(status: u16, kind: &'static str, body: impl Into<Vec<u8>>) -> Response {
        Response { status, kind, headers: Vec::new(), body: body.into() }
    }

    pub fn with(mut self, name: &'static str, value: impl Into<String>) -> Response {
        self.headers.push((name, value.into()));
        self
    }

    pub fn write(&self, s: &mut impl Write, head_only: bool) -> std::io::Result<()> {
        let mut h = head(self.status, self.kind);
        h += &format!("Content-Length: {}\r\n", self.body.len());
        for (n, v) in &self.headers {
            h += &format!("{n}: {v}\r\n");
        }
        h += "\r\n";
        s.write_all(h.as_bytes())?;
        if !head_only {
            s.write_all(&self.body)?;
        }
        s.flush()
    }
}

/// The status line and what every answer has. The page takes nothing from elsewhere but radio-browser.info's
/// list of stations, and can't be put into another.
pub fn head(status: u16, kind: &str) -> String {
    let reason = match status {
        200 => "OK",
        204 => "No Content",
        302 => "Found",
        304 => "Not Modified",
        400 => "Bad Request",
        401 => "Unauthorized",
        403 => "Forbidden",
        404 => "Not Found",
        405 => "Method Not Allowed",
        429 => "Too Many Requests",
        503 => "Service Unavailable",
        _ => "Error",
    };
    format!(
        "HTTP/1.1 {status} {reason}\r\nConnection: close\r\nContent-Type: {kind}\r\nX-Content-Type-Options: nosniff\r\n\
         Referrer-Policy: no-referrer\r\nContent-Security-Policy: default-src 'self'; img-src 'self' data:; \
         connect-src 'self' https://*.api.radio-browser.info; frame-ancestors 'none'; base-uri 'none'; form-action 'none'\r\n"
    )
}
