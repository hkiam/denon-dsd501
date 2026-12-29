//! One station at a time, played through outages.
//!
//! Two threads a station: one gets it into the [`Buffer`] (`feed`), one plays that (`play_out`). While the connection is
//! gone the first tries again, soon and then less often, and the second plays what is there; then silence, so the
//! speaker stays ours, and fills up further than before. Whoever plays another station ends the buffer: both threads see
//! that wherever they wait, and what they still have to say no longer counts (`turn`).

use crate::buffer::{Buffer, Item};
use crate::decode::Decoder;
use crate::frames::{Codec, Framer, NotOurs};
use crate::net::{self, Limits, Piece, Stream, Trouble};
use crate::store::{PLACES, Station, Store};
use serde_json::{Value, json};
use std::sync::{Arc, Condvar, Mutex, MutexGuard};
use std::time::{Duration, Instant};

const MS: Duration = Duration::from_millis(1);

/// Where the sound goes, and what else the speaker hears of us (run.rs; the tests have their own).
pub trait Out: Send + Sync {
    /// A stream begins, its number; what played is gone.
    fn start(&self, rate: u32, channels: u8) -> u64;
    /// Waits while `ahead` is queued. false: another stream or another source has the speaker.
    fn push(&self, stream: u64, pcm: &[i16], ahead: Duration) -> bool;
    fn queued(&self) -> Duration;
    fn stop(&self);
    /// A person wants to hear us.
    fn claim(&self);
    fn session(&self, on: bool);
    fn show(&self, title: &str, artist: &str);
    /// What to go on with should we die; None: nothing.
    fn keep(&self, station: Option<&Station>);
}

#[derive(Clone)]
pub struct Times {
    pub limits: Limits,
    /// this much is here before a station is heard; twice as much after each time it ran dry, up to
    pub first: Duration,
    pub deepest: Duration,
    /// a lost connection again after this, then twice as long, up to
    pub again: Duration,
    pub longest: Duration,
    /// no sound for so long: over. And for one that never had any
    pub give_up: Duration,
    pub give_up_new: Duration,
    /// one that sends less than half of what plays in this is as good as gone
    pub window: Duration,
}

impl Default for Times {
    fn default() -> Times {
        let s = Duration::from_secs;
        Times {
            limits: Limits { connect: s(5), read: s(10) },
            first: s(2),
            deepest: s(12),
            again: 500 * MS,
            longest: s(15),
            give_up: s(15 * 60),
            give_up_new: s(45),
            window: s(20),
        }
    }
}

#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub enum State {
    #[default]
    Idle,
    Connecting,
    Playing,
    /// ran dry
    Reconnecting,
    Paused,
    Error,
}

impl State {
    fn name(self) -> &'static str {
        match self {
            State::Idle => "idle",
            State::Connecting => "connecting",
            State::Playing => "playing",
            State::Reconnecting => "reconnecting",
            State::Paused => "paused",
            State::Error => "error",
        }
    }
}

#[derive(Default)]
struct Now {
    turn: u64, // one per station played
    buffer: Option<Arc<Buffer>>,
    station: Option<Station>,
    state: State,
    trouble: Option<Trouble>, // of the connection; what is played may not know yet
    title: String,
    codec: Option<Codec>,
    kbps: u32,
    version: u64, // of all this and the stations
}

pub struct Radio {
    now: Mutex<Now>,
    changed: Condvar,
    store: Mutex<Store>,
    out: Box<dyn Out>,
    times: Times,
    /// where a kept station's address is looked up again
    pub browsers: Vec<String>,
}

type Reply = Result<Value, &'static str>;

impl Radio {
    pub fn new(store: Store, out: Box<dyn Out>, times: Times) -> Radio {
        let browsers = ["all", "de1", "de2"].map(|h| format!("https://{h}.api.radio-browser.info"));
        Radio {
            now: Mutex::default(),
            changed: Condvar::new(),
            store: Mutex::new(store),
            out,
            times,
            browsers: browsers.to_vec(),
        }
    }

    // ---- what a person does ----

    /// `claim`: they want to hear it, whoever has the speaker.
    pub fn play(self: &Arc<Self>, s: Station, claim: bool) {
        tracing::info!(name = s.name, "station");
        let mut n = self.now.lock().unwrap();
        self.end(&mut n);
        let buffer = Arc::new(Buffer::default());
        n.turn += 1;
        let turn = n.turn;
        n.buffer = Some(buffer.clone());
        n.station = Some(s.clone());
        (n.state, n.trouble, n.title) = (State::Connecting, None, String::new());
        (n.codec, n.kbps) = (None, 0);
        self.out.keep(Some(&s));
        self.out.session(true);
        if claim {
            self.out.claim();
        }
        self.out.show(&s.name, "");
        let (a, b, url) = (self.clone(), buffer.clone(), s.url.clone());
        let feed = std::thread::Builder::new().name("feed".into()).spawn(move || a.feed(turn, s, url, &b));
        let a = self.clone();
        let play = std::thread::Builder::new().name("play".into()).spawn(move || a.play_out(turn, &buffer));
        if feed.is_err() || play.is_err() {
            tracing::error!("no thread for a station");
            self.over(&mut n, State::Error);
        }
        self.told(n);
    }

    /// Its threads end; what is queued is gone.
    fn end(&self, n: &mut Now) {
        if let Some(b) = n.buffer.take() {
            b.end();
        }
        self.out.stop();
    }

    fn over(&self, n: &mut Now, state: State) {
        self.end(n);
        n.state = state;
        self.out.keep(None);
        if state == State::Error {
            let name = n.station.as_ref().map_or("", |s| &s.name);
            self.out.show("Sender nicht erreichbar", name);
        }
    }

    fn told(&self, mut n: MutexGuard<Now>) {
        n.version += 1;
        self.changed.notify_all();
    }

    /// A live stream has nothing to go back to: the connection goes, and `resume` is live again.
    pub fn pause(&self) {
        let mut n = self.now.lock().unwrap();
        if n.buffer.is_some() {
            self.over(&mut n, State::Paused);
            self.told(n);
        }
    }

    pub fn stop(&self) {
        let mut n = self.now.lock().unwrap();
        self.over(&mut n, State::Idle);
        (n.station, n.trouble, n.title) = (None, None, String::new());
        self.out.session(false);
        self.told(n);
    }

    /// The last one, else the first of ours.
    pub fn resume(self: &Arc<Self>) -> Reply {
        let (had, on) = {
            let n = self.now.lock().unwrap();
            (n.station.clone(), n.buffer.is_some())
        };
        if on {
            return Ok(Value::Null);
        }
        let s = had.or_else(|| self.store.lock().unwrap().next(None, 0).cloned()).ok_or("none")?;
        self.play(s, true);
        Ok(Value::Null)
    }

    fn step(self: &Arc<Self>, by: isize) -> Reply {
        let now = self.now.lock().unwrap().station.clone();
        let s = self.store.lock().unwrap().next(now.as_ref(), by).cloned().ok_or("none")?;
        self.play(s, true);
        Ok(Value::Null)
    }

    /// The source key's place, 1-3.
    fn preset(self: &Arc<Self>, place: u8) {
        let s = self.store.lock().unwrap().preset(place).cloned();
        match s {
            Some(s) => self.play(s, true),
            None => {
                tracing::info!(place, "no station on this place of the source key");
                let mut n = self.now.lock().unwrap();
                self.over(&mut n, State::Idle);
                (n.station, n.trouble, n.title) = (None, None, String::new());
                self.out.session(true);
                self.out.claim();
                self.out.show(&format!("Kein Sender auf Platz {place}"), "Auf der Webseite wählen");
                self.told(n);
            }
        }
    }

    /// The speaker's keys, as zd1-audio names them.
    pub fn key(self: &Arc<Self>, key: &str) {
        let on = self.now.lock().unwrap().buffer.is_some();
        let r = match key {
            "pause" => Ok(self.pause()).map(|_| Value::Null),
            "playpause" if on => Ok(self.pause()).map(|_| Value::Null),
            "play" | "playpause" => self.resume(),
            "next" => self.step(1),
            "prev" => self.step(-1),
            k => match k.strip_prefix("preset").and_then(|p| p.parse().ok()) {
                Some(p) if (1..=PLACES).contains(&p) => Ok(self.preset(p)).map(|_| Value::Null),
                _ => Err("key"),
            },
        };
        tracing::info!(key, ?r, "key");
    }

    // ---- commands (run.rs: /run/denon-radio) ----

    /// A line of JSON, and one back: `{"error":CODE}`, or what was asked for.
    pub fn command(self: &Arc<Self>, line: &str) -> String {
        let r = match serde_json::from_str::<Value>(line) {
            Ok(v) => self.act(&v),
            Err(_) => Err("json"),
        };
        match r {
            Ok(Value::Null) => json!({ "ok": true }),
            Ok(v) => v,
            Err(e) => json!({ "error": e }),
        }
        .to_string()
    }

    fn act(self: &Arc<Self>, v: &Value) -> Reply {
        let id = v["id"].as_u64().and_then(|n| u32::try_from(n).ok()).unwrap_or(0);
        let given = || Station::from_json(&v["station"]).ok_or("address");
        let kept = |f: &mut dyn FnMut(&mut Store) -> Result<(), &'static str>| {
            f(&mut self.store.lock().unwrap())?;
            self.told(self.now.lock().unwrap());
            Ok(Value::Null)
        };
        match v["do"].as_str().unwrap_or("") {
            "status" => Ok(self.status().1),
            "stations" => {
                let s = self.store.lock().unwrap();
                Ok(json!({ "stations": s.list.iter().map(Station::to_json).collect::<Vec<_>>() }))
            }
            "play" => {
                let s = match (id, v["station"].is_object()) {
                    (0, false) => return self.resume(),
                    (0, true) => {
                        let s = given()?;
                        // ours of the same: with its place and its name
                        self.store.lock().unwrap().find(&s).cloned().unwrap_or(Station { id: 0, preset: 0, ..s })
                    }
                    _ => self.store.lock().unwrap().get(id).cloned().ok_or("unknown")?,
                };
                self.play(s, true);
                Ok(Value::Null)
            }
            "pause" => Ok(self.pause()).map(|_| Value::Null),
            "stop" => Ok(self.stop()).map(|_| Value::Null),
            "next" => self.step(1),
            "prev" => self.step(-1),
            "add" => {
                let s = self.store.lock().unwrap().add(given()?)?;
                let mut n = self.now.lock().unwrap();
                if let Some(playing) = n.station.as_mut().filter(|p| p.same(&s)) {
                    *playing = s.clone();
                }
                self.told(n);
                Ok(json!({ "station": s.to_json() }))
            }
            "remove" => kept(&mut |s| s.remove(id)),
            "first" => kept(&mut |s| s.first(id)),
            "rename" => kept(&mut |s| s.rename(id, v["name"].as_str().unwrap_or(""))),
            "preset" => {
                let place = v["place"].as_u64().and_then(|p| p.try_into().ok()).ok_or("unknown")?;
                kept(&mut |s| s.place(id, place))
            }
            _ => Err("command"),
        }
    }

    /// Its version, and what the page shows.
    pub fn status(&self) -> (u64, Value) {
        let changes = self.store.lock().unwrap().changes;
        let n = self.now.lock().unwrap();
        let s = n
            .station
            .as_ref()
            .map(|s| json!({ "id": s.id, "uuid": s.uuid, "name": s.name, "url": s.url, "about": s.about }));
        let v = json!({
            "state": n.state.name(),
            "trouble": n.trouble.map(Trouble::code),
            "station": s,
            "title": n.title,
            "codec": n.codec.map(|c| if c == Codec::Mp3 { "MP3" } else { "AAC" }),
            "kbps": n.kbps,
            "stations": changes, // another number: the list is another
        });
        (n.version, v)
    }

    /// Until it isn't `seen` any more, or `wait`.
    pub fn wait(&self, seen: u64, wait: Duration) {
        let n = self.now.lock().unwrap();
        drop(self.changed.wait_timeout_while(n, wait, |n| n.version == seen).unwrap());
    }

    pub fn state(&self) -> State {
        self.now.lock().unwrap().state
    }

    // ---- the station's threads ----

    /// If it is still this one's turn.
    fn mine(&self, turn: u64) -> Option<MutexGuard<'_, Now>> {
        Some(self.now.lock().unwrap()).filter(|n| n.turn == turn && n.buffer.is_some())
    }

    fn set(&self, turn: u64, state: State) {
        if let Some(mut n) = self.mine(turn).filter(|n| n.state != state) {
            tracing::info!(?state, "radio");
            n.state = state;
            self.show(&n);
            self.told(n);
        }
    }

    fn show(&self, n: &Now) {
        let name = n.station.as_ref().map_or("", |s| &s.name);
        match (n.state, &*n.title) {
            (State::Reconnecting, _) => self.out.show("Verbinde neu ...", name),
            (_, "") => self.out.show(name, ""),
            (_, t) => self.out.show(t, name),
        }
    }

    fn feed(&self, turn: u64, s: Station, mut url: String, buffer: &Buffer) {
        let t = &self.times;
        let (mut wait, mut failed, mut looked, mut heard) = (t.again, 0, false, false);
        let mut good = Instant::now();
        loop {
            let mut got = Duration::ZERO;
            let why = match net::open(&url, &t.limits, &|| buffer.ended()) {
                Ok(stream) => self.receive(turn, stream, buffer, &mut got),
                Err(why) => why,
            };
            if buffer.ended() {
                return;
            }
            failed += 1;
            if got > t.first / 2 {
                (good, heard, failed) = (Instant::now(), true, 1);
            }
            if got > t.first * 4 {
                (wait, looked) = (t.again, false);
            }
            tracing::warn!(?why, failed, seconds = got.as_secs(), "the station is gone");
            if let Some(mut n) = self.mine(turn) {
                n.trouble = Some(why);
                self.told(n);
            }
            // it may have moved
            if (why.lasting() || failed >= 3) && !looked && !s.uuid.is_empty() && why != Trouble::Clock {
                looked = true;
                if let Some(new) = self.look_up(&s, &url, buffer) {
                    tracing::info!("the station has another address");
                    let _ = self.store.lock().unwrap().moved(s.id, &new);
                    url = new;
                    continue;
                }
            }
            let most = if heard { t.give_up } else { t.give_up_new };
            if why.lasting() && !heard || good.elapsed() > most {
                if let Some(mut n) = self.mine(turn) {
                    tracing::warn!(?why, "given up");
                    self.over(&mut n, State::Error);
                    self.told(n);
                }
                return;
            }
            buffer.rest(if why.lasting() { t.longest * 2 } else { wait });
            wait = (wait * 2).min(t.longest);
        }
    }

    /// The stream into the buffer until it ends; `got`: how much there was to hear.
    fn receive(&self, turn: u64, mut stream: Stream, buffer: &Buffer, got: &mut Duration) -> Trouble {
        let (mut framer, mut bytes) = (Framer::default(), [0; 4096]);
        let mut window = (Instant::now(), Duration::ZERO);
        while !buffer.ended() {
            match stream.next(&mut bytes) {
                Err(e) => return e.into(),
                Ok(Piece::Title(t)) => buffer.put(Item::Title(t)),
                Ok(Piece::Audio(n)) => framer.put(&bytes[..n]),
            }
            loop {
                match framer.next() {
                    Err(NotOurs) => return Trouble::Format,
                    Ok(None) => break,
                    Ok(Some((h, frame))) => {
                        if got.is_zero() {
                            buffer.put(Item::Gap);
                            self.said(turn, &stream.name, h.codec, h.kbps());
                        }
                        *got += h.time();
                        buffer.put(Item::Frame(h, frame.into()));
                    }
                }
            }
            if window.0.elapsed() > self.times.window {
                if *got - window.1 < self.times.window / 2 {
                    tracing::info!("the station only trickles");
                    return Trouble::Net;
                }
                window = (Instant::now(), *got);
            }
        }
        Trouble::Net
    }

    /// What the station says of itself.
    fn said(&self, turn: u64, name: &str, codec: Codec, kbps: u32) {
        let Some(mut n) = self.mine(turn) else { return };
        (n.codec, n.kbps, n.trouble) = (Some(codec), kbps, None);
        let rename = n.station.as_mut().filter(|s| s.nameless() && !name.is_empty()).map(|s| {
            s.name = name.into();
            s.id
        });
        self.show(&n);
        self.told(n);
        if let Some(id) = rename
            && self.store.lock().unwrap().rename(id, name).is_ok()
        {
            self.told(self.now.lock().unwrap());
        }
    }

    /// The address radio-browser.info has for it now, if it is another.
    fn look_up(&self, s: &Station, had: &str, buffer: &Buffer) -> Option<String> {
        for b in &self.browsers {
            let at = format!("{b}/json/stations/byuuid/{}", s.uuid);
            let Ok(text) = net::get(&at, &self.times.limits, &|| buffer.ended()) else {
                if buffer.ended() {
                    return None;
                }
                continue;
            };
            let v: Value = serde_json::from_slice(&text).ok()?;
            let new =
                ["url", "url_resolved"].iter().filter_map(|k| v[0][*k].as_str()).find(|u| *u != had && *u != s.url);
            return new.filter(|u| Station::from_json(&json!({ "url": u })).is_some()).map(str::to_string);
        }
        None
    }

    fn play_out(&self, turn: u64, buffer: &Buffer) {
        let t = &self.times;
        let mut depth = t.first;
        let mut decoder = Decoder::default();
        let mut stream: Option<(u64, u32, u8)> = None;
        let (mut edge, mut mute) = (Edge::default(), 0);
        let ahead = 800 * MS;
        let gone = || {
            // another source has the speaker, or its turn is over
            if let Some(mut n) = self.mine(turn) {
                tracing::info!("another source has the speaker");
                self.over(&mut n, State::Paused);
                self.told(n);
            }
        };
        loop {
            // fill up; a station that sends no more than what plays gets there, too
            let mut since = None;
            while !buffer.ended() {
                let here = buffer.ahead();
                if !here.is_zero() {
                    since = since.or(Some(Instant::now()));
                }
                if here >= depth || since.is_some_and(|s: Instant| s.elapsed() > depth * 5 / 4) {
                    break;
                }
                match stream {
                    None => buffer.fill(depth, Instant::now() + 100 * MS),
                    Some((s, rate, ch)) => {
                        let silence = vec![0; rate as usize / 20 * usize::from(ch)];
                        if !self.out.push(s, &silence, 200 * MS) {
                            return gone();
                        }
                    }
                }
            }
            loop {
                let wait = if stream.is_some() { self.out.queued().saturating_sub(150 * MS) } else { 200 * MS };
                let mut pcm = Vec::new();
                match buffer.take(wait) {
                    None if buffer.ended() => return,
                    None => break,
                    Some(Item::Title(title)) => {
                        if let Some(mut n) = self.mine(turn).filter(|n| n.title != title) {
                            n.title = title;
                            self.show(&n);
                            self.told(n);
                        }
                    }
                    Some(Item::Gap) => {
                        decoder.gap();
                        pcm = edge.out();
                    }
                    Some(Item::Frame(h, frame)) => match decoder.frame(&h, &frame) {
                        None => mute += 1,
                        Some(s) => {
                            mute = 0;
                            if stream.is_none_or(|o| (o.1, o.2) != (s.rate, s.channels)) {
                                // not over the one whose turn it is by now
                                let Some(_n) = self.mine(turn) else { return };
                                stream = Some((self.out.start(s.rate, s.channels), s.rate, s.channels));
                                edge = Edge::new(s.channels);
                            }
                            pcm = s.pcm;
                            edge.sound(&mut pcm);
                        }
                    },
                }
                if mute > 300 {
                    if let Some(mut n) = self.mine(turn) {
                        tracing::warn!("nothing in it can be decoded");
                        n.trouble = Some(Trouble::Format);
                        self.over(&mut n, State::Error);
                        self.told(n);
                    }
                    return;
                }
                if let Some((s, ..)) = stream
                    && !pcm.is_empty()
                {
                    if !self.out.push(s, &pcm, ahead) {
                        return gone();
                    }
                    self.set(turn, State::Playing);
                }
            }
            if let Some((s, ..)) = stream {
                tracing::info!(?depth, "ran dry");
                self.set(turn, State::Reconnecting);
                self.out.push(s, &edge.out(), ahead);
                depth = (depth * 2).min(t.deepest);
            }
        }
    }
}

/// No clicks where the sound stops and starts: 5 ms down to nothing and up again.
#[derive(Default)]
struct Edge {
    last: Vec<i16>, // a sample per channel
    soft: bool,
}

const EDGE: i32 = 256;

impl Edge {
    fn new(channels: u8) -> Edge {
        Edge { last: vec![0; channels.into()], soft: true }
    }

    /// From the last sample to silence.
    fn out(&mut self) -> Vec<i16> {
        let silent = vec![0; self.last.len()];
        let last = std::mem::replace(&mut self.last, silent);
        if std::mem::replace(&mut self.soft, true) {
            return Vec::new(); // it is silent
        }
        (1..=EDGE).flat_map(|i| last.iter().map(move |s| (i32::from(*s) * (EDGE - i) / EDGE) as i16)).collect()
    }

    fn sound(&mut self, pcm: &mut [i16]) {
        let ch = self.last.len();
        if std::mem::take(&mut self.soft) {
            for (i, f) in pcm.chunks_mut(ch).take(EDGE as usize).enumerate() {
                f.iter_mut().for_each(|s| *s = (i32::from(*s) * i as i32 / EDGE) as i16);
            }
        }
        if let Some(l) = pcm.chunks_exact(ch).last() {
            self.last.copy_from_slice(l);
        }
    }
}
