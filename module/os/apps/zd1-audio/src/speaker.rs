//! The speaker, through zd1-linkd's socket /run/zd1link (module/os/README.md): a source's play state, whether a sender
//! is connected (`session`) and the sender's volume go to the MCU; the speaker's keys come back to the source
//! (`Event::Key`; a key meant for another source is dropped), its volume (`level`, and `Event::Volume` when the knob
//! or the remote changed it), `Event::Release` when the speaker leaves the module's input (`audio off`: pause the
//! sender), `select` (chosen on the speaker) as a play key, and
//! `yield`/`resume` say whether another source has the speaker (`yielded`, and `Event::Yield` so the source can pause
//! its sender). A source still playing when it gets the speaker back (`select`, `resume`) says so again: zd1-linkd
//! then makes it the one playing. `confirm` asks the person at the speaker to allow something (ON/OFF held 5 s).
//! Reconnects when zd1-linkd isn't there (yet). ZD1_LINK=PATH: another socket (lab runs kept away from the MCU).

use std::io::{BufRead, BufReader, Write};
use std::os::unix::net::UnixStream;
use std::sync::atomic::{AtomicBool, AtomicU16, Ordering};
use std::sync::{Arc, Condvar, Mutex};
use std::time::{Duration, Instant};
use zd1_hostlink::{codec, msg};

/// What the speaker tells a source.
#[derive(Clone, Copy, Debug, PartialEq)]
pub enum Event<'a> {
    /// A key: "play", "pause", "playpause", "next", "prev"; `playing`: whether we last reported playing
    Key { key: &'a str, playing: bool },
    /// Another source has the speaker now: pause the sender; `playing`: whether we last reported playing
    Yield { playing: bool },
    /// The speaker's volume changed on the speaker (knob, keys, remote: not by our `volume`), 0-100 % of the range
    /// a module may use
    Volume(u32),
    /// The speaker left the module's input (another source, standby): pause the sender if it plays
    Release { playing: bool },
}

#[derive(Clone)]
pub struct Speaker {
    link: Arc<Mutex<Link>>,
    source: &'static str,
    yielded: Arc<AtomicBool>,
    replies: Arc<Replies>,
}

/// The MCU's answers to our host link requests (`host SEQ HEX` both ways), by sequence number.
#[derive(Default)]
struct Replies {
    got: Mutex<Vec<(u16, Vec<u8>)>>,
    came: Condvar,
    seq: AtomicU16,
}

struct Link {
    stream: Option<UnixStream>,
    state: &'static str, // what we last reported (sent again on reconnect)
    session: bool,
    volume: Option<String>,
    track: Option<String>, // the line with the title and artist
    level: Option<u32>,    // the speaker's volume: its last report or our last `volume`
    audio: Option<bool>,   // the module is the speaker's input (`audio on|off`)
}

impl Speaker {
    /// The link for `source` (our name to zd1-linkd: `state playing <source>`, `yield <other>`); `events` gets the
    /// speaker's keys and yields, on the link's thread.
    pub fn start(source: &'static str, events: impl Fn(Event) + Send + 'static) -> Self {
        let sp = Speaker {
            link: Arc::new(Mutex::new(Link {
                stream: None,
                state: "stopped",
                session: false,
                volume: None,
                track: None,
                level: None,
                audio: None,
            })),
            source,
            yielded: Arc::new(AtomicBool::new(false)),
            replies: Arc::default(),
        };
        let s2 = sp.clone();
        std::thread::spawn(move || s2.run(events));
        sp
    }

    /// Another source has the speaker: no output until it lets go.
    pub fn yielded(&self) -> bool {
        self.yielded.load(Ordering::Relaxed)
    }

    /// The speaker has the module as its input (`audio on`, or not told otherwise yet).
    pub fn audio_on(&self) -> bool {
        self.link.lock().unwrap().audio != Some(false)
    }

    /// The speaker's volume (0-100) as far as we know it: what zd1-linkd last said, or our last `volume`.
    pub fn level(&self) -> Option<u32> {
        self.link.lock().unwrap().level
    }

    /// A line to zd1-linkd (dropped while it isn't connected; the state and volume are resent on connect).
    pub fn send(&self, line: &str) {
        let mut l = self.link.lock().unwrap();
        if let Some(v) = line.strip_prefix("volume ") {
            l.volume = Some(v.to_string());
            l.level = v.parse().ok().or(l.level);
        }
        write_line(&mut l.stream, line);
    }

    pub fn state(&self, state: &'static str) {
        let mut l = self.link.lock().unwrap();
        if l.state != state {
            l.state = state;
            tracing::info!(state, "speaker");
            write_line(&mut l.stream, &format!("state {state} {}", self.source));
        }
    }

    /// What plays, for a speaker with a display.
    pub fn track(&self, title: &str, artist: &str) {
        // a line of its own, its fields by tabs
        let one = |s: &str| s.replace(|c: char| c.is_control(), " ");
        let line = format!("track {}\t{}\t{}", self.source, one(title), one(artist));
        let mut l = self.link.lock().unwrap();
        if l.track.as_deref() != Some(&line) {
            write_line(&mut l.stream, &line);
            l.track = Some(line);
        }
    }

    /// A sender is connected (an AirPlay client, a Spotify Connect session) or gone: the speaker lists us as a source.
    pub fn session(&self, on: bool) {
        let mut l = self.link.lock().unwrap();
        if l.session != on {
            l.session = on;
            if !on {
                l.track = None;
            }
            tracing::info!(on, "session");
            write_line(&mut l.stream, &format!("session {} {}", if on { "on" } else { "off" }, self.source));
        }
    }

    /// A person at the speaker allows what the module asks (setting the speaker up for a home): ON/OFF held 5 s
    /// within 30 s while the LED flashes purple. It is the MCU's `Unlock` from the module, which waits for the hold
    /// and opens nothing else (docs/protocol/host.md). Blocks until then: true if it was held; false if nobody did,
    /// another confirmation was waiting (`Error BUSY`), or zd1-linkd isn't there.
    pub fn confirm(&self) -> bool {
        let Ok(req) = codec::encode_msg(&msg::Unlock) else {
            return false;
        };
        let seq = self.replies.seq.fetch_add(1, Ordering::Relaxed);
        {
            let mut l = self.link.lock().unwrap();
            if l.stream.is_none() {
                tracing::warn!("confirm: no link to the speaker");
                return false;
            }
            write_line(&mut l.stream, &format!("host {seq} {}", zd1_text::hex(&req)));
        }
        // the MCU's 30 s and zd1-linkd's margin
        let end = Instant::now() + Duration::from_secs(40);
        let mut got = self.replies.got.lock().unwrap();
        loop {
            if let Some(i) = got.iter().position(|r| r.0 == seq) {
                let (_, reply) = got.remove(i);
                let answer = codec::decode(&reply).map(|m| m.name().to_string());
                tracing::info!(?answer, "confirm: the speaker's answer");
                return answer.as_deref() == Ok("Ok");
            }
            let left = end.saturating_duration_since(Instant::now());
            if left.is_zero() {
                tracing::warn!("confirm: no answer from the speaker");
                return false;
            }
            got = self.replies.came.wait_timeout(got, left).unwrap().0;
        }
    }

    /// Our sender starts a stream. While another source has the speaker that is a person who pressed play here: the
    /// newest has it (an AirPlay session doesn't say again that it was picked) [HW 2026-12-28: silent after Spotify was
    /// picked and refused to play].
    pub fn starts(&self) {
        if self.yielded() {
            self.intent();
        }
    }

    /// A person picked this receiver (on the phone, in the app): the speaker switches to it and says so.
    pub fn intent(&self) {
        tracing::info!("picked: telling the speaker");
        write_line(&mut self.link.lock().unwrap().stream, &format!("intent {}", self.source));
    }

    fn run(&self, events: impl Fn(Event)) {
        // ZD1_LINK: another socket (lab runs that must not reach the MCU: no pick, no amp)
        let path = std::env::var("ZD1_LINK").unwrap_or_else(|_| "/run/zd1link".into());
        loop {
            let Ok(s) = UnixStream::connect(&path) else {
                std::thread::sleep(Duration::from_secs(2));
                continue;
            };
            {
                let mut l = self.link.lock().unwrap();
                l.stream = s.try_clone().ok();
                let (state, session, vol, track) = (l.state, l.session, l.volume.clone(), l.track.clone());
                write_line(&mut l.stream, &format!("state {state} {}", self.source));
                if session {
                    write_line(&mut l.stream, &format!("session on {}", self.source));
                }
                if let Some(v) = vol {
                    write_line(&mut l.stream, &format!("volume {v}"));
                }
                if let Some(t) = track {
                    write_line(&mut l.stream, &t);
                }
            }
            for line in BufReader::new(s).lines() {
                let Ok(line) = line else { break };
                let (cmd, arg) = line.split_once(' ').unwrap_or((line.as_str(), ""));
                match (cmd, arg) {
                    ("key", k) => {
                        // `key KEY [SOURCE]`: for the source in front, or everyone
                        let (key, to) = k.split_once(' ').unwrap_or((k, self.source));
                        if to != self.source {
                            continue;
                        }
                        let playing = self.link.lock().unwrap().state == "playing";
                        events(Event::Key { key, playing });
                    }
                    ("select", src) if src == self.source => {
                        // chosen on the speaker: resume the sender
                        tracing::info!("chosen on the speaker: resuming the sender");
                        self.yielded.store(false, Ordering::Relaxed);
                        let playing = self.reclaim();
                        events(Event::Key { key: "play", playing });
                    }
                    ("yield", src) if src != self.source => {
                        tracing::info!(src, "another source has the speaker: pausing the sender");
                        self.yielded.store(true, Ordering::Relaxed);
                        let playing = self.link.lock().unwrap().state == "playing";
                        events(Event::Yield { playing });
                    }
                    // ours, whoever had it: also from one that was picked and never played, whose `resume` never comes
                    ("yield", _) => self.yielded.store(false, Ordering::Relaxed),
                    ("resume", src) if src != self.source => {
                        if self.yielded.swap(false, Ordering::Relaxed) {
                            tracing::info!(src, "the other source stopped: the speaker is ours again");
                            self.reclaim();
                        }
                    }
                    ("audio", on) => {
                        // on a connect, then when the speaker enters / leaves us
                        let was = self.link.lock().unwrap().audio.replace(on == "on");
                        if was == Some(true) && on == "off" {
                            let playing = self.link.lock().unwrap().state == "playing";
                            events(Event::Release { playing });
                        }
                    }
                    ("host", r) => {
                        // `host SEQ HEX`: the MCU's answer to our request (`confirm`)
                        if let Some((seq, reply)) =
                            r.split_once(' ').and_then(|(s, h)| Some((s.parse::<u16>().ok()?, zd1_text::unhex(h)?)))
                        {
                            let mut got = self.replies.got.lock().unwrap();
                            if got.len() >= 8 {
                                got.remove(0); // answers nobody waits for any more don't pile up
                            }
                            got.push((seq, reply));
                            self.replies.came.notify_all();
                        }
                    }
                    ("volume", v) => {
                        if let Ok(v) = v.parse::<u32>() {
                            // on a connect, then the speaker's changes
                            let was = self.link.lock().unwrap().level.replace(v);
                            if was.is_some() && was != Some(v) {
                                events(Event::Volume(v));
                            }
                        }
                    }
                    _ => {}
                }
            }
            {
                // the link's program restarts, not the speaker: its first `audio off` is no release (that paused the
                // sender [HW 2026-12-28]); our `playing`, said again above, gets the speaker back
                let mut l = self.link.lock().unwrap();
                (l.stream, l.audio) = (None, None);
            }
            std::thread::sleep(Duration::from_secs(1));
        }
    }
}

impl Speaker {
    /// The speaker is ours again: if we still play, say so (zd1-linkd makes the newest `playing` the one playing).
    /// Whether we play.
    fn reclaim(&self) -> bool {
        let mut l = self.link.lock().unwrap();
        let playing = l.state == "playing";
        if playing {
            write_line(&mut l.stream, &format!("state playing {}", self.source));
        }
        playing
    }
}

fn write_line(stream: &mut Option<UnixStream>, line: &str) {
    if let Some(s) = stream
        && s.write_all(format!("{line}\n").as_bytes()).is_err()
    {
        *stream = None;
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::os::unix::net::UnixListener;

    /// `confirm` asks the MCU for the hold (`Unlock`, a `host` request through zd1-linkd) and takes its answer: Ok is
    /// held, an Error (DENIED: nobody held ON/OFF) isn't.
    #[test]
    fn confirm_is_the_mcus_unlock_and_the_newest_has_the_speaker() {
        let path = std::env::temp_dir().join(format!("zd1-speaker-{}", std::process::id()));
        let _ = std::fs::remove_file(&path);
        let listener = UnixListener::bind(&path).unwrap();
        // SAFETY: the only test that reads the variable, set before the link's thread starts
        unsafe { std::env::set_var("ZD1_LINK", &path) };
        let sp = Speaker::start("test", |_| {});
        let (s, _) = listener.accept().unwrap();
        let linkd = std::thread::spawn(move || {
            let mut w = s.try_clone().unwrap();
            let mut asked = Vec::new();
            for line in BufReader::new(s).lines() {
                let line = line.unwrap();
                let Some((seq, hex)) = line.strip_prefix("host ").and_then(|r| r.split_once(' ')) else {
                    continue;
                };
                asked.push(codec::decode(&zd1_text::unhex(hex).unwrap()).unwrap().name());
                let reply = if asked.len() == 1 {
                    codec::encode_msg(&msg::Ok).unwrap()
                } else {
                    codec::error_reply(zd1_hostlink::Err::Denied, "nobody held ON/OFF")
                };
                writeln!(w, "host {seq} {}", zd1_text::hex(&reply)).unwrap();
                if asked.len() == 2 {
                    break;
                }
            }
            // another one is picked, and never plays
            writeln!(w, "yield other").unwrap();
            let mut l = String::new();
            BufReader::new(w.try_clone().unwrap()).read_line(&mut l).unwrap();
            assert_eq!(l, "intent test\n");
            writeln!(w, "yield test").unwrap();
            asked
        });
        while sp.link.lock().unwrap().stream.is_none() {
            std::thread::sleep(Duration::from_millis(10));
        }
        assert!(sp.confirm(), "held");
        assert!(!sp.confirm(), "not held");
        let until = |yielded: bool| {
            for _ in 0..500 {
                if sp.yielded() == yielded {
                    return;
                }
                std::thread::sleep(Duration::from_millis(10));
            }
            panic!("yielded stays {}", !yielded);
        };
        until(true);
        sp.starts();
        until(false);
        assert_eq!(linkd.join().unwrap(), ["Unlock", "Unlock"]);
        let _ = std::fs::remove_file(&path);
    }
}
