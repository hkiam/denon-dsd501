//! A speaker that isn't there, for the page (main.rs) and the tests (src/tests.rs).

use super::auth::Store;
use super::speaker::{Live, Speaker};
use serde_json::{Value, json};
use std::collections::BTreeMap;
use std::io::Read;
use std::sync::{Arc, Mutex};
use std::time::{Duration, Instant};

use denon_radio::{Out, Radio, Station, Store as Stations, Times};

const DELIVERED: &str = "$5$CocoonDSD501$3.WTT6Ryf9WkE806K0AU5Dsqxrn7EmWZE9i4zX23xo5";

pub struct Fake {
    pub live: Arc<Live>,
    pub radio: Arc<Radio>,
    pub said: Mutex<Vec<String>>,
    pub settings: Mutex<BTreeMap<String, String>>,
    networks: Mutex<Vec<String>>,
    pub password: Mutex<Option<String>>,
    pub store: Mutex<String>,
    pub at_the_speaker: Mutex<bool>,
    system: Mutex<Value>,
}

impl Fake {
    pub fn new() -> Fake {
        let live = Arc::new(Live::default());
        let out = Silent { live: live.clone(), ..Silent::default() };
        let f = Fake {
            live,
            radio: Arc::new(Radio::new(Stations::open(None), Box::new(out), Times::default())),
            said: Mutex::default(),
            settings: Mutex::new(
                [
                    ("name", "Wohnzimmer"),
                    ("airplay", "on"),
                    ("spotify", "on"),
                    ("snapcast", "off"),
                    ("bluetooth", "on"),
                    ("radio", "on"),
                    ("spotify.bitrate", "320"),
                    ("snapcast.latency", "0"),
                    ("wifi.mode", "dhcp"),
                    ("eth.mode", "dhcp"),
                ]
                .map(|(k, v)| (k.into(), v.into()))
                .into(),
            ),
            networks: Mutex::new(vec!["Zuhause".into()]),
            password: Mutex::default(),
            store: Mutex::default(),
            at_the_speaker: Mutex::new(true),
            system: Mutex::new(
                json!({ "running": "rescue", "good": null, "trial": false, "failed": "", "a": null, "b": null }),
            ),
        };
        f.live.update(|v| {
            *v = json!({
                "link": true, "name": "Wohnzimmer", "volume": 34, "front": "airplay", "front_state": "playing",
                "wifi": "connected", "eth_link": false,
                "now": { "who": "AirPlay", "title": "Teardrop", "artist": "Massive Attack" },
                "bluetooth": { "adapter": "on", "pairing": "off", "phones": "1", "peer": "" },
                "panel": { "answers": "on", "power": "on", "mute": "off", "source": "net", "max": "80", "start": "100",
                    "brightness": "2", "language": "de", "clock": "auto", "zone": "1", "summer": "off", "sleep": "0",
                    "netstandby": "on", "autostandby": "on", "black": "off" },
            });
        });
        f.status();
        f
    }

    /// The radio's status, as the real page's server has it.
    pub fn status(&self) -> u64 {
        let (seen, status) = self.radio.status();
        self.live.update(|v| v["radio"] = status);
        seen
    }
}

/// The real radio, without a sound; and what denon-linkd would make of it.
#[derive(Default)]
struct Silent {
    live: Arc<Live>,
    until: Mutex<(u64, Option<Instant>, u64)>,
}
impl Silent {
    fn front(&self, state: &str) {
        self.live.update(|v| (v["front"], v["front_state"]) = ("radio".into(), state.into()));
    }
}
impl Out for Silent {
    fn start(&self, rate: u32, channels: u8) -> u64 {
        self.front("playing");
        let mut u = self.until.lock().unwrap();
        *u = (u.0 + 1, None, u64::from(rate) * u64::from(channels));
        u.0
    }
    fn push(&self, stream: u64, pcm: &[i16], ahead: Duration) -> bool {
        while self.queued() > ahead {
            std::thread::sleep(Duration::from_millis(5));
        }
        let mut u = self.until.lock().unwrap();
        let from = u.1.unwrap_or(Instant::now()).max(Instant::now());
        u.1 = Some(from + Duration::from_micros(pcm.len() as u64 * 1_000_000 / u.2.max(1)));
        u.0 == stream
    }
    fn queued(&self) -> Duration {
        self.until.lock().unwrap().1.map_or(Duration::ZERO, |u| u.saturating_duration_since(Instant::now()))
    }
    fn stop(&self) {
        let mut u = self.until.lock().unwrap();
        *u = (u.0 + 1, None, 0);
        drop(u);
        if self.live.get()["front"] == "radio" {
            self.front("paused");
        }
    }
    fn claim(&self) {
        self.front("paused");
    }
    fn session(&self, on: bool) {
        if !on && self.live.get()["front"] == "radio" {
            self.live.update(|v| (v["front"], v["front_state"]) = ("none".into(), "stopped".into()));
        }
    }
    fn show(&self, title: &str, artist: &str) {
        self.live.update(|v| v["now"] = json!({ "who": "radio", "title": title, "artist": artist }));
    }
    fn keep(&self, _: Option<&Station>) {}
}

impl Speaker for Fake {
    fn live(&self) -> &Live {
        &self.live
    }
    fn say(&self, line: &str) -> Result<(), String> {
        self.said.lock().unwrap().push(line.into());
        if self.live.get()["front"] == "radio"
            && let Some(key) = line.strip_prefix("press ")
        {
            self.radio.key(key);
            return Ok(());
        }
        let w: Vec<&str> = line.split(' ').collect();
        self.live.update(|v| match w[..] {
            ["panel", "volume", n] => v["volume"] = n.parse::<u32>().unwrap_or(0).into(),
            ["panel", k, x] => v["panel"][k] = if k == "clock" && x != "auto" { "manual" } else { x }.into(),
            ["press", "playpause"] => {
                let playing = v["front_state"] == "playing";
                v["front_state"] = if playing { "paused" } else { "playing" }.into();
            }
            _ => {}
        });
        Ok(())
    }
    fn bluetooth(&self, line: &str) -> Result<(), String> {
        self.said.lock().unwrap().push(format!("bluetooth {line}"));
        self.live.update(|v| match line {
            "pairing on" => v["bluetooth"]["pairing"] = "on".into(),
            "pairing off" => v["bluetooth"]["pairing"] = "off".into(),
            "connect" => v["bluetooth"]["peer"] = "Telefon".into(),
            "disconnect" => v["bluetooth"]["peer"] = "".into(),
            "forget" => v["bluetooth"] = json!({ "adapter": "on", "pairing": "on", "phones": "0", "peer": "" }),
            _ => {}
        });
        Ok(())
    }
    fn radio(&self, command: &Value) -> Result<Value, String> {
        let r = serde_json::from_str(&self.radio.command(&command.to_string())).map_err(|e| e.to_string());
        self.status();
        r
    }
    fn settings(&self) -> Value {
        let networks: Vec<Value> =
            self.networks.lock().unwrap().iter().map(|n| json!({ "ssid": n, "open": false })).collect();
        json!({
            "settings": *self.settings.lock().unwrap(),
            "system": *self.system.lock().unwrap(),
            "networks": networks,
            "pairings": 2,
            "info": { "os": "zd1-os demo release", "boot": "0123456789ab", "eth_ip": "", "wifi_ip": "192.0.2.20",
                "wifi": "connected", "wifi_ssid": networks.first().map(|n| n["ssid"].clone()), "signal": 57,
                "bssid": "02:00:00:00:00:01", "eth_link": false, "mac": "02:00:00:00:00:02",
                "host": "denon-cocoon-demo.local", "uptime": 8040 },
        })
    }
    fn set(&self, key: &str, value: &str) -> Result<(), String> {
        match key {
            "wifi.add" => {
                let ssid = value.splitn(if value.starts_with("wpa2") { 3 } else { 2 }, ' ').last().unwrap_or_default();
                self.networks.lock().unwrap().insert(0, ssid.into());
            }
            "wifi.forget" => self.networks.lock().unwrap().retain(|n| n != value),
            "eth.gateway" if value == "refused" => return Err("refused".into()),
            _ => {
                self.settings.lock().unwrap().insert(key.into(), value.into());
            }
        }
        if key == "name" {
            self.live.update(|v| v["name"] = value.into());
        }
        Ok(())
    }
    fn stored(&self, key: &str) -> String {
        self.settings.lock().unwrap().get(key).cloned().unwrap_or_default()
    }
    fn list(&self, what: &str) -> Result<Value, String> {
        Ok(if what == "scan" {
            json!([
                { "ssid": "Zuhause", "signal": 57, "security": "psk" },
                { "ssid": "Nachbarnetz", "signal": 74, "security": "psk" },
                { "ssid": "Gäste", "signal": 66, "security": "open" },
                { "ssid": "Neues Haus", "signal": 80, "security": "sae" },
            ])
        } else {
            json!([{ "name": "musikserver", "host": "192.0.2.7", "port": 1704 }])
        })
    }
    fn pressed(&self) -> bool {
        *self.at_the_speaker.lock().unwrap()
    }
    fn password(&self) -> String {
        self.password.lock().unwrap().clone().unwrap_or(DELIVERED.into())
    }
    fn set_password(&self, hash: Option<&str>) -> Result<(), String> {
        *self.password.lock().unwrap() = hash.map(String::from);
        Ok(())
    }
    fn password_is_delivered(&self) -> bool {
        self.password.lock().unwrap().is_none()
    }
    fn store(&self) -> Store {
        Store::parse(&self.store.lock().unwrap())
    }
    fn save(&self, s: &Store) -> Result<(), String> {
        *self.store.lock().unwrap() = s.text();
        Ok(())
    }
    fn random(&self) -> String {
        let mut b = [0u8; 32];
        std::fs::File::open("/dev/urandom").and_then(|mut f| f.read_exact(&mut b)).expect("/dev/urandom");
        zd1_text::hex(&b)
    }
    fn log(&self, name: &str) -> Option<String> {
        Some(format!("[{name}] nothing to say\n"))
    }
    fn restart(&self) {
        let mut s = self.system.lock().unwrap();
        s["running"] = s["next"].clone();
    }
    /// The file's first line counts; "broken" as its version fails its trial.
    fn update(&self, from: &mut dyn std::io::Read) -> Result<String, String> {
        let mut all = Vec::new();
        from.read_to_end(&mut all).map_err(|_| "damaged")?;
        let head = String::from_utf8_lossy(all.split(|b| *b == b'\n').next().unwrap_or_default()).into_owned();
        let f: Vec<&str> = head.split(' ').collect();
        let ["DSD501-SYSTEM", "1", version, _, length, _] = f[..] else { return Err("file".into()) };
        if length.parse() != Ok(all.len() - head.len() - 1) {
            return Err("damaged".into());
        }
        let mut s = self.system.lock().unwrap();
        let to = if s["running"] == "a" { "b" } else { "a" };
        s[to] = version.into();
        if version == "broken" {
            s["failed"] = format!("{to} web").into();
            s["next"] = s["running"].clone();
        } else {
            (s["failed"], s["good"], s["next"]) = ("".into(), to.into(), to.into());
        }
        Ok(version.into())
    }
    fn start_next(&self, what: &str) -> Result<(), String> {
        let mut s = self.system.lock().unwrap();
        if what != "rescue" && s[what].as_str().is_none() {
            return Err("empty".into());
        }
        s["next"] = what.into();
        Ok(())
    }
}
