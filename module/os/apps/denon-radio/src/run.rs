//! The output, the speaker, /run/denon-radio, and going on after a crash.
//!
//! The socket takes a line of JSON and answers one (`Radio::command`); after `watch` the status comes, and again
//! whenever it changed.

use crate::radio::{Out, Radio, Times};
use crate::store::{Station, Store};
use serde_json::{Value, json};
use std::io::{BufRead, BufReader, Read, Write};
use std::os::unix::net::{UnixListener, UnixStream};
use std::path::PathBuf;
use std::sync::atomic::{AtomicU32, Ordering};
use std::sync::{Arc, Mutex};
use std::time::{Duration, Instant};
use zd1_audio::{Args, Event, Output, Speaker, Stream};

const SOURCE: &str = "radio"; // our name to denon-linkd
const SOCKET: &str = "/run/denon-radio";
/// What plays, while it does; gone with the power.
const NOW: &str = "/run/denon-radio.now";
const USAGE: &str = "denon-radio [--device hw:0,0] [--dir /data/zd1/radio] [-v] | --ask '{\"do\":\"status\"}'";
/// denon-linkd hears that the source key's places are ours (it may have restarted), and NOW is fresh.
const SAY: Duration = Duration::from_secs(10);
/// A station we die of isn't played over and over.
const TRIES: u32 = 3;

struct Real {
    speaker: Speaker,
    output: Output,
    now: Mutex<(u64, Option<(Stream, u32)>, Option<Instant>)>, // the stream: ours, the output's and its rate; claimed then
    tries: AtomicU32,
}

impl Out for Real {
    fn start(&self, rate: u32, channels: u8) -> u64 {
        let mut n = self.now.lock().unwrap();
        n.0 += 1;
        n.1 = Some((self.output.start_stream(rate, channels, 16), rate));
        n.0
    }
    fn push(&self, stream: u64, pcm: &[i16], ahead: Duration) -> bool {
        // denon-linkd's word that the speaker is ours is on its way
        let claimed = self.now.lock().unwrap().2;
        while self.speaker.yielded() && claimed.is_some_and(|t| t.elapsed() < Duration::from_secs(3)) {
            std::thread::sleep(Duration::from_millis(20));
        }
        let Some((s, _)) = Some(self.now.lock().unwrap()).filter(|n| n.0 == stream).and_then(|n| n.1) else {
            return false;
        };
        self.output.push_paced(s, pcm, ahead.as_millis() as usize, &self.speaker)
    }
    fn queued(&self) -> Duration {
        let rate = self.now.lock().unwrap().1.map_or(44100, |s| s.1);
        Duration::from_millis(self.output.queued() as u64 * 1000 / u64::from(rate))
    }
    fn stop(&self) {
        let mut n = self.now.lock().unwrap();
        n.0 += 1;
        if n.1.take().is_some() {
            self.output.stop();
        }
    }
    fn claim(&self) {
        self.now.lock().unwrap().2 = Some(Instant::now());
        self.speaker.intent();
    }
    fn session(&self, on: bool) {
        self.speaker.session(on);
    }
    fn show(&self, title: &str, artist: &str) {
        self.speaker.track(title, artist);
    }
    fn keep(&self, station: Option<&Station>) {
        let _ = match station {
            Some(s) => {
                let v = json!({ "station": s.to_json(), "tries": self.tries.load(Ordering::Relaxed) });
                std::fs::write(NOW, v.to_string())
            }
            None => std::fs::remove_file(NOW),
        };
    }
}

pub fn main() {
    zd1_compat::init();
    let args = Args::parse(USAGE, &["--name", "--device", "--dir", "--ask"], &["-v"]);
    if let Some(line) = args.get("--ask") {
        return ask(line);
    }
    args.log();
    // the speaker's events may come before the radio is there
    let radio: Arc<Mutex<Option<Arc<Radio>>>> = Arc::default();
    let r = radio.clone();
    let speaker = Speaker::start(SOURCE, move |ev| {
        let Some(r) = r.lock().unwrap().clone() else { return };
        match ev {
            Event::Key { key, .. } => r.key(key),
            Event::Yield { .. } | Event::Release { .. } => r.pause(),
            Event::Volume(_) => {}
        }
    });
    let (resume, tries) = left_off();
    let out = Real {
        speaker: speaker.clone(),
        output: Output::start(args.device(), speaker.clone()),
        now: Mutex::default(),
        tries: AtomicU32::new(tries),
    };
    let dir = PathBuf::from(args.get("--dir").unwrap_or("/data/zd1/radio"));
    let the = Arc::new(Radio::new(Store::open(Some(dir.join("stations.json"))), Box::new(out), Times::default()));
    *radio.lock().unwrap() = Some(the.clone());
    speaker.send("presets radio");
    if let Some(s) = resume {
        tracing::info!(tries, "going on where we died");
        the.play(s, false);
    }
    let _ = std::fs::remove_file(SOCKET);
    match UnixListener::bind(SOCKET) {
        Ok(l) => {
            std::thread::spawn(move || {
                for s in l.incoming().flatten() {
                    let the = the.clone();
                    let _ = std::thread::Builder::new().name("ask".into()).spawn(move || serve(s, &the));
                }
            });
        }
        Err(e) => tracing::error!(%e, SOCKET),
    }
    loop {
        std::thread::sleep(SAY);
        speaker.send("presets radio");
        if let Ok(f) = std::fs::File::options().write(true).open(NOW) {
            let _ = f.set_modified(std::time::SystemTime::now());
        }
    }
}

/// What played when we died a moment ago, and how often that was so already.
fn left_off() -> (Option<Station>, u32) {
    let read = || -> Option<(Station, u32)> {
        let age = std::fs::metadata(NOW).ok()?.modified().ok()?.elapsed().unwrap_or_default();
        let v: Value = serde_json::from_slice(&std::fs::read(NOW).ok()?).ok()?;
        let fresh = age < 3 * SAY;
        Some((Station::from_json(&v["station"]).filter(|_| fresh)?, v["tries"].as_u64()? as u32 + 1))
    };
    let was = read();
    let _ = std::fs::remove_file(NOW);
    match was {
        Some((s, n)) if n <= TRIES => (Some(s), n),
        _ => (None, 0),
    }
}

fn serve(s: UnixStream, radio: &Arc<Radio>) -> std::io::Result<()> {
    s.set_read_timeout(Some(Duration::from_secs(5)))?;
    s.set_write_timeout(Some(Duration::from_secs(5)))?;
    let mut w = s.try_clone()?;
    let mut r = BufReader::new(s);
    loop {
        let mut line = String::new();
        if r.by_ref().take(8192).read_line(&mut line)? == 0 {
            return Ok(());
        }
        if line.trim() != "watch" {
            writeln!(w, "{}", radio.command(line.trim()))?;
            continue;
        }
        loop {
            let (seen, v) = radio.status();
            writeln!(w, "{v}")?;
            radio.wait(seen, Duration::from_secs(20)); // then again, so one that is gone is noticed
        }
    }
}

fn ask(line: &str) {
    let r = UnixStream::connect(SOCKET).and_then(|mut s| {
        writeln!(s, "{line}")?;
        let mut from = BufReader::new(s);
        loop {
            let mut a = String::new();
            if from.read_line(&mut a)? == 0 {
                return Ok(());
            }
            print!("{a}");
            if line != "watch" {
                return Ok(());
            }
        }
    });
    if let Err(e) = r {
        zd1_sys::die("denon-radio", &format!("{SOCKET}: {e}"));
    }
}
