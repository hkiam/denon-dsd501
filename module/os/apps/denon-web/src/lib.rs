//! denon-web: the Denon DSD-501's own page on port 80. It brings everything it needs: no other site, no cloud, no
//! account. The page (`ui/`) is made for this speaker; the server has its files inside.
//!
//! `http` is the protocol, `auth` the password, `api` what the page may ask, `speaker` what that takes; all without the
//! real speaker, tested on the host. `imp` is the real one: denon-linkd's socket, the settings, init.

pub mod api;
pub mod auth;
pub mod http;
pub mod speaker;

#[cfg(target_os = "linux")]
mod imp;
#[cfg(target_os = "linux")]
pub use imp::main;
#[cfg(test)]
mod tests;

use api::{Answer, Api};
use auth::Need;
use http::{Request, Response, Upload};
use speaker::Speaker;
use std::io::Write;
use std::net::{TcpListener, TcpStream};
use std::sync::Arc;
use std::sync::atomic::{AtomicUsize, Ordering};
use std::time::{Duration, Instant};

/// Connections at once; the open pages' events among them.
const CONNECTIONS: usize = 24;
const PAGES: usize = 12;
const STACK: usize = 128 * 1024;

/// The page's files: path, type, bytes.
const FILES: &[(&str, &str, &[u8])] = &[
    ("/", "text/html; charset=utf-8", include_bytes!("../ui/index.html")),
    ("/app.css", "text/css; charset=utf-8", include_bytes!("../ui/app.css")),
    ("/app.js", "text/javascript; charset=utf-8", include_bytes!("../ui/app.js")),
    ("/manifest.webmanifest", "application/manifest+json", include_bytes!("../ui/manifest.webmanifest")),
    ("/cocoon.webp", "image/webp", include_bytes!("../ui/cocoon.webp")),
    ("/icon.svg", "image/svg+xml", include_bytes!("../ui/icon.svg")),
    ("/icon-180.png", "image/png", include_bytes!("../ui/icon-180.png")),
    ("/icon-512.png", "image/png", include_bytes!("../ui/icon-512.png")),
];

/// The file at `path`; the browser asks each time whether its copy is still the one.
fn file(r: &Request) -> Response {
    // what a phone asks on a network it doesn't know, and old bookmarks: the page
    let path = if r.path == "/favicon.ico" { "/icon.svg" } else { &r.path };
    let Some((_, kind, bytes)) = FILES.iter().find(|f| f.0 == path) else {
        return Response::new(302, "text/plain", "").with("Location", "/");
    };
    use sha2::{Digest, Sha256};
    let tag = format!("\"{}\"", &zd1_text::hex(&Sha256::digest(bytes))[..16]);
    if r.header("if-none-match") == tag {
        return Response::new(304, kind, "").with("ETag", tag);
    }
    Response::new(200, kind, *bytes).with("ETag", tag).with("Cache-Control", "no-cache")
}

/// Counted while it lives.
struct Count(Arc<AtomicUsize>);
impl Count {
    fn take(of: &Arc<AtomicUsize>, most: usize) -> Option<Count> {
        let c = Count(of.clone());
        (of.fetch_add(1, Ordering::Relaxed) < most).then_some(c)
    }
}
impl Drop for Count {
    fn drop(&mut self) {
        self.0.fetch_sub(1, Ordering::Relaxed);
    }
}

pub fn serve<S: Speaker>(l: TcpListener, speaker: Arc<S>) {
    let api = Arc::new(Api::new(speaker));
    let (all, pages) = (Arc::new(AtomicUsize::new(0)), Arc::new(AtomicUsize::new(0)));
    let ticks = api.clone();
    let _ = std::thread::Builder::new().stack_size(STACK).spawn(move || {
        loop {
            std::thread::sleep(Duration::from_secs(1));
            ticks.tick(Instant::now());
        }
    });
    for s in l.incoming() {
        let Ok(s) = s else {
            std::thread::sleep(Duration::from_millis(100)); // out of files
            continue;
        };
        let Some(one) = Count::take(&all, CONNECTIONS) else { continue };
        let (api, pages) = (api.clone(), pages.clone());
        let _ = std::thread::Builder::new().stack_size(STACK).spawn(move || {
            let _one = one;
            let _ = connection(s, &api, &pages);
        });
    }
}

fn connection<S: Speaker>(mut s: TcpStream, api: &Api<S>, pages: &Arc<AtomicUsize>) -> std::io::Result<()> {
    s.set_read_timeout(Some(Duration::from_secs(10)))?;
    s.set_write_timeout(Some(Duration::from_secs(10)))?;
    s.set_nodelay(true)?;
    let r = match Request::read(&mut s) {
        Ok(r) => r,
        Err(0) => return Ok(()),
        Err(status) => return Response::new(status, "text/plain", "").write(&mut s, false),
    };
    let head_only = r.method == "HEAD";
    if !r.path.starts_with("/api/") {
        let a = if head_only || r.method == "GET" { file(&r) } else { Response::new(405, "text/plain", "") };
        return a.write(&mut s, head_only);
    }
    match api.answer(&r, Instant::now()) {
        Answer::Is(a) => a.write(&mut s, head_only),
        Answer::Update => {
            let mut from = Upload::new(&r, &mut s);
            let (a, restart) = api.update(&mut from);
            // a browser that is still sending doesn't hear why not
            let _ = std::io::copy(&mut from, &mut std::io::sink());
            let sent = a.write(&mut s, false);
            if restart {
                api.speaker.restart();
            }
            sent
        }
        Answer::Live => {
            let Some(_page) = Count::take(pages, PAGES) else {
                return Response::new(503, "text/plain", "").write(&mut s, false);
            };
            live(&mut s, api, &r)
        }
    }
}

/// The state, and again whenever it changes, for as long as the page is open and its visitor may see it.
fn live<S: Speaker>(s: &mut TcpStream, api: &Api<S>, r: &Request) -> std::io::Result<()> {
    s.write_all(format!("{}Cache-Control: no-store\r\n\r\n", http::head(200, "text/event-stream")).as_bytes())?;
    let mut seen = 0;
    while api.may(r, Need::Operate) {
        match api.speaker.live().after(seen, Duration::from_secs(10)) {
            Some((n, v)) => {
                seen = n;
                s.write_all(format!("data: {v}\n\n").as_bytes())?;
                std::thread::sleep(Duration::from_millis(50)); // a turned volume comes in bursts
            }
            None => s.write_all(b": still here\n\n")?,
        }
    }
    Ok(())
}
