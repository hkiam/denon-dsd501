//! The whole player against a station that misbehaves, on this machine's loopback; the sound goes to a clock.

use crate::net::Limits;
use crate::radio::{Out, Radio, State, Times};
use crate::store::{Station, Store};
use serde_json::{Value, json};
use std::io::{Read, Write};
use std::net::{TcpListener, TcpStream};
use std::sync::atomic::{AtomicBool, Ordering};
use std::sync::{Arc, Mutex};
use std::time::{Duration, Instant};

const MS: Duration = Duration::from_millis(1);

/// A speaker without a sound: takes samples as fast as they would play.
#[derive(Default)]
struct Heard {
    stream: u64,
    until: Option<Instant>,
    said: Vec<String>,
}
#[derive(Clone, Default)]
struct Speaker {
    heard: Arc<Mutex<Heard>>,
    taken: Arc<AtomicBool>, // by another source
}

impl Speaker {
    fn say(&self, s: impl Into<String>) {
        self.heard.lock().unwrap().said.push(s.into());
    }
    fn said(&self) -> Vec<String> {
        std::mem::take(&mut self.heard.lock().unwrap().said)
    }
}

impl Out for Speaker {
    fn start(&self, rate: u32, channels: u8) -> u64 {
        self.say(format!("start {rate} {channels}"));
        let mut h = self.heard.lock().unwrap();
        h.stream += 1;
        h.until = None;
        h.stream
    }
    fn push(&self, stream: u64, pcm: &[i16], ahead: Duration) -> bool {
        while self.queued() > ahead {
            std::thread::sleep(MS);
        }
        let mut h = self.heard.lock().unwrap();
        if h.stream != stream || self.taken.load(Ordering::Relaxed) {
            return false;
        }
        let from = h.until.unwrap_or(Instant::now()).max(Instant::now());
        h.until = Some(from + Duration::from_micros(pcm.len() as u64 * 1_000_000 / 88200));
        true
    }
    fn queued(&self) -> Duration {
        let u = self.heard.lock().unwrap().until;
        u.map_or(Duration::ZERO, |u| u.saturating_duration_since(Instant::now()))
    }
    fn stop(&self) {
        let mut h = self.heard.lock().unwrap();
        (h.stream, h.until) = (h.stream + 1, None);
    }
    fn claim(&self) {
        self.say("claim");
    }
    fn session(&self, on: bool) {
        self.say(format!("session {on}"));
    }
    fn show(&self, title: &str, artist: &str) {
        self.say(format!("show {title}|{artist}"));
    }
    fn keep(&self, s: Option<&Station>) {
        self.say(format!("keep {}", s.is_some()));
    }
}

/// `n` silent MP3 frames of 26 ms, 128 kbit/s, 44.1 kHz, stereo.
fn frames(n: usize) -> Vec<u8> {
    let mut f = vec![0u8; 417];
    f[..4].copy_from_slice(&[0xFF, 0xFB, 0x90, 0x64]);
    f.repeat(n)
}
const OK: &str = "HTTP/1.1 200 OK\r\nContent-Type: audio/mpeg\r\n\r\n";

/// `answer` gets each connection: which one it is, what was asked for.
fn station(answer: impl Fn(usize, &str, &mut TcpStream) + Send + Sync + 'static) -> String {
    let l = TcpListener::bind("127.0.0.1:0").unwrap();
    let at = format!("http://{}", l.local_addr().unwrap());
    let answer = Arc::new(answer);
    std::thread::spawn(move || {
        for (n, s) in l.incoming().enumerate() {
            let (mut s, answer) = (s.unwrap(), answer.clone());
            std::thread::spawn(move || {
                let mut asked = Vec::new();
                let mut b = [0; 1];
                while !asked.ends_with(b"\r\n\r\n") && s.read(&mut b).is_ok_and(|n| n > 0) {
                    asked.push(b[0]);
                }
                answer(n, &String::from_utf8(asked).unwrap(), &mut s);
            });
        }
    });
    at
}

/// As a station does: some ahead, then as it plays; `n` pieces of 78 ms, or until nobody listens.
fn live(s: &mut TcpStream, n: usize) {
    let _ = s.write_all(&frames(12));
    for _ in 0..n {
        if s.write_all(&frames(3)).is_err() {
            return;
        }
        std::thread::sleep(78 * MS);
    }
}

fn rig() -> (Arc<Radio>, Speaker) {
    let times = Times {
        limits: Limits { connect: 300 * MS, read: 300 * MS },
        first: 200 * MS,
        deepest: 500 * MS,
        again: 20 * MS,
        longest: 100 * MS,
        give_up: 1500 * MS,
        give_up_new: 700 * MS,
        window: 600 * MS,
    };
    let s = Speaker::default();
    let mut r = Radio::new(Store::default(), Box::new(s.clone()), times);
    r.browsers.clear();
    (Arc::new(r), s)
}

fn play(r: &Arc<Radio>, url: &str) {
    let a = r.command(&json!({ "do": "play", "station": { "name": "S", "url": url } }).to_string());
    assert_eq!(a, "{\"ok\":true}");
}

fn until(r: &Radio, state: State) {
    let t = Instant::now();
    while r.state() != state {
        assert!(t.elapsed() < 6000 * MS, "stays {:?}, not {state:?}: {}", r.state(), r.status().1);
        std::thread::sleep(2 * MS);
    }
}
fn trouble(r: &Radio) -> Value {
    r.status().1["trouble"].clone()
}

#[test]
fn plays_with_its_titles_and_names() {
    let at = station(|_, asked, s| {
        assert!(asked.contains("Icy-MetaData: 1\r\n") && asked.starts_with("GET /a?b=c HTTP/1.1\r\n"), "{asked}");
        s.write_all(b"ICY 200 OK\r\nicy-name:Radio Eins\r\nicy-metaint: 1000\r\nContent-Type: audio/mpeg\r\n\r\n")
            .unwrap();
        let mut title = b"\x02StreamTitle='A - B';".to_vec();
        title.resize(33, 0);
        for (i, p) in frames(400).chunks(1000).enumerate() {
            let meta = if i == 3 { &title[..] } else { &[0] };
            if s.write_all(p).and_then(|_| s.write_all(if p.len() == 1000 { meta } else { &[] })).is_err() {
                return;
            }
        }
        std::thread::sleep(3000 * MS);
    });
    let (r, s) = rig();
    let a = r.command(&json!({ "do": "add", "station": { "url": format!("{at}/a?b=c") } }).to_string());
    assert!(a.contains("127.0.0.1"), "{a}");
    r.key("play"); // nothing played yet: the first of ours
    until(&r, State::Playing);
    std::thread::sleep(100 * MS);
    let v = r.status().1;
    assert_eq!(
        (&v["title"], &v["station"]["name"], &v["codec"], &v["kbps"]),
        (&json!("A - B"), &json!("Radio Eins"), &json!("MP3"), &json!(127))
    );
    assert!(r.command("{\"do\":\"stations\"}").contains("Radio Eins"), "the kept one has its name, too");
    let said = s.said();
    assert_eq!(said[..4], ["keep true", "session true", "claim", "show 127.0.0.1|"]);
    assert!(said.contains(&"start 44100 2".into()) && said.contains(&"show A - B|Radio Eins".into()), "{said:?}");
    r.key("playpause");
    assert_eq!((r.state(), s.queued()), (State::Paused, Duration::ZERO));
    r.key("playpause");
    until(&r, State::Playing);
    r.command("{\"do\":\"stop\"}");
    assert_eq!(s.said().last().unwrap(), "session false");
}

#[test]
fn a_cut_shorter_than_the_buffer_isnt_heard() {
    let came = Arc::new(AtomicBool::new(false));
    let c = came.clone();
    let at = station(move |n, _, s| {
        c.store(n > 0, Ordering::Relaxed);
        s.write_all(OK.as_bytes()).unwrap();
        s.write_all(&frames(60)).unwrap(); // 1.5 s, then cut
        if n > 0 {
            live(s, 100);
        }
    });
    let (r, s) = rig();
    play(&r, &at);
    until(&r, State::Playing);
    let t = Instant::now();
    while t.elapsed() < 2500 * MS {
        assert_eq!(r.state(), State::Playing);
        assert!(!s.queued().is_zero(), "a hole after {:?}", t.elapsed());
        std::thread::sleep(MS);
    }
    assert!(came.load(Ordering::Relaxed), "it did happen");
    assert_eq!(trouble(&r), Value::Null);
}

#[test]
fn an_outage_is_waited_out_in_silence() {
    // up, then nobody there, then up again
    let down = Arc::new(AtomicBool::new(false));
    let d = down.clone();
    let at = station(move |_, _, s| {
        if d.load(Ordering::Relaxed) {
            return; // cut at once
        }
        s.write_all(OK.as_bytes()).unwrap();
        s.write_all(&frames(12)).unwrap();
        while !d.load(Ordering::Relaxed) && s.write_all(&frames(3)).is_ok() {
            std::thread::sleep(78 * MS);
        }
    });
    let (r, s) = rig();
    play(&r, &at);
    until(&r, State::Playing);
    down.store(true, Ordering::Relaxed);
    until(&r, State::Reconnecting);
    assert_eq!(trouble(&r), "net");
    for _ in 0..300 {
        assert!(!s.queued().is_zero(), "the speaker would go");
        std::thread::sleep(MS);
    }
    assert!(s.said().contains(&"show Verbinde neu ...|S".into()));
    down.store(false, Ordering::Relaxed);
    until(&r, State::Playing);
    assert_eq!(trouble(&r), Value::Null);
    assert_eq!(s.said().last().unwrap(), "show S|");
    // and one that never ends
    down.store(true, Ordering::Relaxed);
    until(&r, State::Reconnecting);
    until(&r, State::Error);
    let said = s.said();
    assert_eq!(said[said.len() - 2..], ["keep false", "show Sender nicht erreichbar|S"]);
    // a person can always try again
    down.store(false, Ordering::Relaxed);
    r.key("play");
    until(&r, State::Playing);
}

#[test]
fn silence_and_trickles_count_as_gone() {
    for trickle in [false, true] {
        let at = station(move |n, _, s| {
            s.write_all(OK.as_bytes()).unwrap();
            if n > 0 {
                return live(s, 60);
            }
            s.write_all(&frames(12)).unwrap();
            for b in frames(1) {
                if trickle && s.write_all(&[b]).is_err() {
                    return;
                }
                std::thread::sleep(20 * MS);
            }
        });
        let (r, _) = rig();
        play(&r, &at);
        until(&r, State::Playing);
        until(&r, State::Reconnecting);
        until(&r, State::Playing);
    }
}

#[test]
fn what_never_will_play_says_so_soon() {
    let cases = [
        ("HTTP/1.0 404 Not Found\r\n\r\n", "gone"),
        ("HTTP/1.1 302 Found\r\nLocation: /\r\n\r\n", "gone"), // around and around
        ("HTTP/1.1 200 OK\r\nContent-Type: text/html\r\n\r\n<html>", "format"),
        ("HTTP/1.1 200 OK\r\nContent-Type: application/ogg\r\n\r\nOggS", "format"),
        ("HTTP/1.1 200 OK\r\n\r\nOggS\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0", "format"),
        ("HTTP/1.1 200 OK\r\nContent-Type: application/vnd.apple.mpegurl\r\n\r\n#EXTM3U\n#EXT-X-VERSION:3\n", "format"),
        ("SSH-2.0-x\r\n", "format"),
    ];
    for (answer, why) in cases {
        let at = station(move |_, _, s| s.write_all(answer.as_bytes()).unwrap());
        let (r, _) = rig();
        play(&r, &at);
        until(&r, State::Error);
        assert_eq!(trouble(&r), why, "{answer}");
    }
    // these may come back: tried for a while
    for answer in ["", "HTTP/1.1 503 Busy\r\n\r\n", "HTTP/1.1 200 OK\r\n\r\n"] {
        let at = station(move |_, _, s| s.write_all(answer.as_bytes()).unwrap());
        let (r, _) = rig();
        play(&r, &at);
        std::thread::sleep(300 * MS);
        assert_eq!(r.state(), State::Connecting);
        until(&r, State::Error);
    }
    let (r, _) = rig();
    play(&r, "http://127.0.0.1:1/");
    until(&r, State::Error);
    assert_eq!(trouble(&r), "net");
}

#[test]
fn over_playlists_redirects_and_chunks() {
    let at = station(|_, asked, s| {
        let path = asked.split(' ').nth(1).unwrap();
        let a = match path {
            "/list.pls" => {
                "HTTP/1.1 200 OK\r\nContent-Type: audio/x-scpls\r\n\r\n[playlist]\nFile1=/dead\nFile2=/moved\n".into()
            }
            "/moved" => "HTTP/1.1 301 Moved\r\nLocation: here;x\r\n\r\n".into(),
            "/here;x" => {
                s.write_all(b"HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n").unwrap();
                for p in frames(200).chunks(1111) {
                    let _ = s.write_all(&[format!("{:X};q=1\r\n", p.len()).as_bytes(), p, b"\r\n"].concat());
                }
                return std::thread::sleep(1000 * MS);
            }
            _ => String::from("HTTP/1.1 410 Gone\r\n\r\n"),
        };
        s.write_all(a.as_bytes()).unwrap();
    });
    let (r, _) = rig();
    play(&r, &format!("{at}/list.pls"));
    until(&r, State::Playing);
    assert_eq!(trouble(&r), Value::Null);
}

#[test]
fn a_station_that_moved_is_found_again() {
    let new = station(|_, _, s| {
        let _ = s.write_all(OK.as_bytes());
        live(s, 60);
    });
    const ID: &str = "00000000-0000-0000-0000-00000000000a";
    let old = station(|_, _, s| s.write_all(b"HTTP/1.1 404 Not Found\r\n\r\n").unwrap());
    let old2 = old.clone();
    let answer = json!([{ "url_resolved": new, "url": old2 }]).to_string();
    let browser = station(move |_, asked, s| {
        assert!(asked.starts_with(&format!("GET /json/stations/byuuid/{ID} ")));
        let head = format!("HTTP/1.1 200 OK\r\nContent-Length: {}\r\n\r\n{answer}", answer.len());
        s.write_all(head.as_bytes()).unwrap();
        std::thread::sleep(1000 * MS); // the length says it all
    });
    let (r, _) = rig();
    let mut r = Arc::into_inner(r).unwrap();
    r.browsers = vec!["http://127.0.0.1:1".into(), browser];
    let r = Arc::new(r);
    r.command(&json!({ "do": "add", "station": { "uuid": ID, "name": "S", "url": old } }).to_string());
    r.key("preset1");
    until(&r, State::Playing);
    assert!(r.command("{\"do\":\"stations\"}").contains(&new));
}

#[test]
fn another_source_and_quick_fingers() {
    let at = station(|_, _, s| {
        let _ = s.write_all(OK.as_bytes());
        live(s, 60);
    });
    let (r, s) = rig();
    for n in 0..5 {
        let v = json!({ "do": "add", "station": { "name": format!("S{n}"), "url": format!("{at}/{n}") } });
        r.command(&v.to_string());
    }
    for _ in 0..23 {
        r.key("next");
        std::thread::sleep(3 * MS);
    }
    until(&r, State::Playing);
    std::thread::sleep(300 * MS);
    assert_eq!(r.status().1["station"]["name"], "S2");
    s.said();
    s.taken.store(true, Ordering::Relaxed);
    until(&r, State::Paused);
    s.taken.store(false, Ordering::Relaxed);
    std::thread::sleep(200 * MS);
    assert_eq!((r.state(), s.said()), (State::Paused, vec!["keep false".to_string()]), "not by itself");
    // a place of the source key without a station
    r.command("{\"do\":\"preset\",\"id\":3,\"place\":0}");
    r.key("preset3");
    assert_eq!(r.state(), State::Idle);
    assert!(s.said().contains(&"show Kein Sender auf Platz 3|Auf der Webseite wählen".into()));
}

#[test]
fn commands_that_make_no_sense() {
    let (r, _) = rig();
    for (c, why) in [
        ("", "json"),
        ("{}", "command"),
        ("[1]", "command"),
        ("{\"do\":\"play\"}", "none"),
        ("{\"do\":\"next\"}", "none"),
        ("{\"do\":\"play\",\"id\":7}", "unknown"),
        ("{\"do\":\"play\",\"station\":{\"url\":\"ftp://x\"}}", "address"),
        ("{\"do\":\"rename\",\"id\":7,\"name\":\"x\"}", "unknown"),
        ("{\"do\":\"preset\",\"id\":7,\"place\":300}", "unknown"),
    ] {
        assert_eq!(r.command(c), json!({ "error": why }).to_string(), "{c}");
    }
    r.pause();
    r.stop();
    assert_eq!(r.state(), State::Idle);
}
