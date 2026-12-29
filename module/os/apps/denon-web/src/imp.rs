//! The real speaker: denon-linkd's socket (`/run/zd1link`), the settings (zd1-settings), init.

use crate::auth::Store;
use crate::speaker::{Live, Speaker};
use serde_json::{Map, Value, json};
use std::collections::HashMap;
use std::io::{BufRead, BufReader, Read, Write};
use std::net::TcpListener;
use std::os::unix::net::UnixStream;
use std::sync::mpsc::{Sender, channel};
use std::sync::{Arc, Mutex};
use std::time::Duration;
use zd1_hostlink::codec::{self, Msg, Val};
use zd1_hostlink::{Record, Ty, msg};
use zd1_settings::password;

const SOCKET: &str = "/run/zd1link";
const BLUETOOTH: &str = "/run/denon-bt";
const RADIO: &str = "/run/denon-radio";
/// Of the State record, what somebody who may only operate the speaker sees.
const SHOWN: [&str; 9] = ["name", "volume", "input", "front", "front_state", "senders", "eth_link", "wifi", "signal"];

/// The host link requests under way, by their number; the last one's.
type Waiting = (u16, HashMap<u16, Sender<Vec<u8>>>);

#[derive(Default)]
struct Real {
    live: Live,
    state: Mutex<Value>,
    link: Mutex<Option<UnixStream>>,
    waiting: Mutex<Waiting>,
}

fn say(s: &str) {
    println!("[denon-web] {s}");
}

pub fn main() {
    let speaker = Arc::new(Real::default());
    let l = match TcpListener::bind(("0.0.0.0", 80)) {
        Ok(l) => l,
        Err(e) => zd1_sys::die("denon-web", &format!("port 80: {e}")),
    };
    let hub = speaker.clone();
    std::thread::spawn(move || {
        loop {
            if let Err(e) = hub.listen() {
                say(&e);
            }
            *hub.link.lock().unwrap() = None;
            hub.waiting.lock().unwrap().1.clear();
            hub.live.update(|v| v["link"] = false.into());
            std::thread::sleep(Duration::from_secs(1));
        }
    });
    let bt = speaker.clone();
    std::thread::spawn(move || {
        loop {
            if bt.bluetooth("").is_err() {
                bt.live.update(|v| v["bluetooth"] = Value::Null); // switched off
            }
            std::thread::sleep(Duration::from_secs(2));
        }
    });
    let radio = speaker.clone();
    std::thread::spawn(move || {
        loop {
            let _ = radio.watch_radio();
            radio.live.update(|v| v["radio"] = Value::Null); // switched off, or it starts again
            std::thread::sleep(Duration::from_secs(2));
        }
    });
    say("up on port 80");
    crate::serve(l, speaker);
}

/// A message's fields as JSON: enums by their names in small letters.
fn json_of(m: &Msg) -> Map<String, Value> {
    m.fields()
        .map(|(f, v)| {
            let v = match (v, f.ty) {
                (Val::N(n), Ty::Enum(e)) => codec::enum_name(e, *n).unwrap_or("?").to_lowercase().into(),
                (Val::N(n), _) => (*n).into(),
                (Val::B(b), _) => (*b).into(),
                (Val::S(s), _) => String::from_utf8_lossy(s).into_owned().into(),
            };
            (f.name.to_string(), v)
        })
        .collect()
}

impl Real {
    /// denon-linkd's lines, until it goes away.
    fn listen(&self) -> Result<(), String> {
        let s = UnixStream::connect(SOCKET).map_err(|e| format!("{SOCKET}: {e}"))?;
        let mut w = s.try_clone().map_err(|e| e.to_string())?;
        w.write_all(b"subscribe state\nsubscribe panel\n").map_err(|e| e.to_string())?;
        *self.link.lock().unwrap() = Some(w);
        self.live.update(|v| v["link"] = true.into());
        for l in BufReader::new(s).lines() {
            let l = l.map_err(|e| e.to_string())?;
            let (kind, rest) = l.split_once(' ').unwrap_or((&l, ""));
            match kind {
                "state" => {
                    let Some(m) = zd1_text::unhex(rest).and_then(|b| codec::decode(&b).ok()) else { continue };
                    let all = json_of(&m);
                    self.live.update(|v| {
                        for k in SHOWN {
                            v[k] = all.get(k).cloned().unwrap_or_default();
                        }
                    });
                    *self.state.lock().unwrap() = all.into();
                }
                // ahead of the State record, which comes once a second
                "volume" => self.live.update(|v| v["volume"] = rest.parse::<u32>().unwrap_or(0).into()),
                "panel" => {
                    let p: Map<String, Value> =
                        rest.split(' ').filter_map(|p| p.split_once('=')).map(|(k, v)| (k.into(), v.into())).collect();
                    self.live.update(|v| v["panel"] = p.into());
                }
                "now" => {
                    let mut f = rest.split('\t');
                    let mut next = || f.next().unwrap_or_default().to_string();
                    let now = json!({ "who": next(), "title": next(), "artist": next() });
                    self.live.update(|v| v["now"] = now);
                }
                "host" => {
                    let Some((seq, h)) = rest.split_once(' ') else { continue };
                    let to = seq.parse().ok().and_then(|n: u16| self.waiting.lock().unwrap().1.remove(&n));
                    if let (Some(to), Some(b)) = (to, zd1_text::unhex(h)) {
                        let _ = to.send(b);
                    }
                }
                _ => {}
            }
        }
        Err("denon-linkd went away".into())
    }

    /// denon-radio's status, each time it changed.
    fn watch_radio(&self) -> std::io::Result<()> {
        let mut s = UnixStream::connect(RADIO)?;
        s.set_read_timeout(Some(Duration::from_secs(60)))?; // it says so every 20 s at least
        s.write_all(b"watch\n")?;
        for l in BufReader::new(s).lines() {
            if let Ok(status) = serde_json::from_str::<Value>(&l?) {
                self.live.update(|v| v["radio"] = status);
            }
        }
        Ok(())
    }

    /// A host link request, its answer.
    fn ask(&self, m: &[u8], wait: Duration) -> Result<Msg, String> {
        let (tx, rx) = channel();
        let seq = {
            let mut w = self.waiting.lock().unwrap();
            w.0 = w.0.wrapping_add(1);
            let n = w.0;
            w.1.insert(n, tx);
            n
        };
        self.say(&format!("host {seq} {}", zd1_text::hex(m)))?;
        let r = rx.recv_timeout(wait);
        self.waiting.lock().unwrap().1.remove(&seq);
        let r = codec::decode(&r.map_err(|_| "keine Antwort".to_string())?).map_err(|e| e.to_string())?;
        if r.name() == "Error" { Err(r.s("text")) } else { Ok(r) }
    }

    fn record(&self, which: Record) -> Result<Vec<u8>, String> {
        let mut all = Vec::new();
        loop {
            let q = [("record", Val::N(which.value() as u32)), ("offset", Val::N(all.len() as u32))];
            let m = codec::encode("ModRecord", &q).map_err(|e| e.to_string())?;
            let r = self.ask(&m, Duration::from_secs(5))?;
            let piece = r.bytes("data");
            all.extend_from_slice(piece);
            if piece.is_empty() || all.len() >= r.n("total") as usize {
                return Ok(all);
            }
        }
    }
}

impl Speaker for Real {
    fn live(&self) -> &Live {
        &self.live
    }

    fn say(&self, line: &str) -> Result<(), String> {
        match &mut *self.link.lock().unwrap() {
            Some(s) => s.write_all(format!("{line}\n").as_bytes()).map_err(|e| e.to_string()),
            None => Err("Der Lautsprecher startet noch.".into()),
        }
    }

    fn bluetooth(&self, line: &str) -> Result<(), String> {
        let answer = || -> std::io::Result<String> {
            let mut s = UnixStream::connect(BLUETOOTH)?;
            s.set_read_timeout(Some(Duration::from_secs(3)))?;
            s.write_all(format!("{line}\n").as_bytes())?;
            let mut l = String::new();
            BufReader::new(s).read_line(&mut l)?;
            Ok(l)
        };
        let l = answer().map_err(|_| "Bluetooth ist ausgeschaltet.".to_string())?;
        let l = l.trim_end_matches('\n');
        if l.starts_with("error") {
            return Err("Der Bluetooth-Stick ist gerade nicht erreichbar.".into());
        }
        let status: Map<String, Value> =
            l.split('\t').filter_map(|p| p.split_once('=')).map(|(k, v)| (k.into(), v.into())).collect();
        self.live.update(|v| v["bluetooth"] = status.into());
        Ok(())
    }

    fn radio(&self, command: &Value) -> Result<Value, String> {
        let answer = || -> std::io::Result<Value> {
            let mut s = UnixStream::connect(RADIO)?;
            s.set_read_timeout(Some(Duration::from_secs(5)))?;
            s.write_all(format!("{command}\n").as_bytes())?;
            let mut l = String::new();
            BufReader::new(s).read_line(&mut l)?;
            Ok(serde_json::from_str(&l)?)
        };
        answer().map_err(|_| "Das Internetradio ist ausgeschaltet oder startet gerade.".to_string())
    }

    fn settings(&self) -> Value {
        let all = zd1_settings::load();
        let settings: Map<String, Value> = zd1_settings::fields()
            .map(|f| f.key())
            .map(|k| {
                let v = zd1_settings::get_from(&all, &k).unwrap_or_default();
                (k.clone(), zd1_settings::shown(&k, &v).into())
            })
            .collect();
        let networks: Vec<Value> =
            zd1_settings::networks().iter().map(|n| json!({ "ssid": n.ssid, "open": n.psk.is_none() })).collect();
        let state = self.state.lock().unwrap().clone();
        let about = |k: &str| state.get(k).cloned().unwrap_or_default();
        let mac = std::fs::read_to_string("/sys/class/net/eth0/address").unwrap_or_default();
        let up = std::fs::read_to_string("/proc/uptime").unwrap_or_default();
        let host = std::fs::read_to_string("/proc/sys/kernel/hostname").unwrap_or_default();
        let info: Map<String, Value> =
            ["os", "boot", "eth_ip", "wifi_ip", "wifi", "wifi_ssid", "bssid", "signal", "eth_link"]
                .into_iter()
                .map(|k| (k.into(), about(k)))
                .chain([
                    ("mac".into(), mac.trim().to_uppercase().into()),
                    ("host".into(), format!("{}.local", host.trim()).into()),
                    ("uptime".into(), up.split('.').next().and_then(|s| s.parse::<u64>().ok()).into()),
                ])
                .collect();
        let plan = zd1_slot::plan::Plan::load();
        let running = zd1_slot::boot().running;
        let slot = |s: Option<zd1_slot::Slot>| s.map(zd1_slot::Slot::name);
        let version = |s| zd1_slot::stamp(s).map(|t| t.split(' ').next().unwrap_or_default().to_string());
        let system = json!({
            "running": slot(running).unwrap_or("rescue"),
            "good": slot(plan.good),
            "trial": running.is_some() && plan.trial == running,
            "failed": plan.failed,
            "a": version(zd1_slot::Slot::A),
            "b": version(zd1_slot::Slot::B),
        });
        json!({
            "system": system,
            "settings": settings,
            "networks": networks,
            "pairings": zd1_settings::pairings().len(),
            "info": info,
        })
    }

    fn set(&self, key: &str, value: &str) -> Result<(), String> {
        if zd1_settings::action(key).is_some() {
            zd1_settings::act(key, value)?;
        } else {
            zd1_settings::set(key, value)?;
        }
        say(&format!("setting {key} = {}", zd1_settings::shown(key, value)));
        zd1_settings::apply(key);
        Ok(())
    }

    fn stored(&self, key: &str) -> String {
        zd1_settings::load().remove(key).unwrap_or_default()
    }

    fn list(&self, what: &str) -> Result<Value, String> {
        let b = self.record(if what == "scan" { Record::Scan } else { Record::Servers })?;
        if let Some(why) = b.strip_prefix(b"!") {
            return Err(String::from_utf8_lossy(why).into_owned());
        }
        let l = codec::decode_list(&b).map_err(|e| e.to_string())?;
        Ok(l.iter().map(|m| Value::from(json_of(m))).collect())
    }

    fn pressed(&self) -> bool {
        codec::encode_msg(&msg::Unlock).is_ok_and(|m| self.ask(&m, Duration::from_secs(35)).is_ok())
    }

    fn password(&self) -> String {
        password::hash()
    }
    fn set_password(&self, hash: Option<&str>) -> Result<(), String> {
        say(if hash.is_some() { "a new password" } else { "the delivered password again" });
        password::set(hash)
    }
    fn password_is_delivered(&self) -> bool {
        password::hash() == password::DELIVERED
    }

    fn store(&self) -> Store {
        Store::parse(&std::fs::read_to_string(password::WEB).unwrap_or_default())
    }
    fn save(&self, s: &Store) -> Result<(), String> {
        zd1_sys::write_private(password::WEB, &s.text()).map_err(|e| e.to_string())
    }

    fn random(&self) -> String {
        let mut b = [0u8; 32];
        // no number, no login: better than one that can be guessed
        std::fs::File::open("/dev/urandom").and_then(|mut f| f.read_exact(&mut b)).expect("/dev/urandom");
        zd1_text::hex(&b)
    }

    fn log(&self, name: &str) -> Option<String> {
        let part = |p: String| std::fs::read(p).ok().map(|b| String::from_utf8_lossy(&b).into_owned());
        let old = part(format!("/var/log/{name}.log.1")).unwrap_or_default();
        part(format!("/var/log/{name}.log")).map(|new| old + &new)
    }

    fn update(&self, from: &mut dyn Read) -> Result<String, String> {
        const RECEIVERS: [&str; 5] = ["airplay", "spotify", "snapcast", "radio", "bluetooth"];
        let all = |verb: &str| {
            for r in RECEIVERS {
                let _ = zd1_svc::request(&format!("{verb} {r}"));
            }
        };
        let mut stopped = false;
        let mut from = from;
        let done = zd1_slot::package::update(&mut from, || {
            say("an update: the receivers stop, the slot is erased");
            stopped = true;
            all("stop"); // they want the memory and the time it takes
        });
        match done {
            Ok((version, s)) => {
                say(&format!("update {version} in slot {}", s.name()));
                Ok(version)
            }
            Err(e) => {
                say(&format!("update refused, {}: {}", e.0, e.1));
                if stopped {
                    all("start");
                }
                Err(e.0.into())
            }
        }
    }

    fn start_next(&self, what: &str) -> Result<(), String> {
        say(&zd1_slot::plan::Plan::start_next(what)?);
        Ok(())
    }

    fn restart(&self) {
        say("restart asked for on the page");
        std::thread::spawn(|| {
            std::thread::sleep(Duration::from_secs(1)); // the answer first
            unsafe {
                libc::sync();
                libc::kill(1, libc::SIGTERM); // init stops the services and restarts
            }
        });
    }
}
