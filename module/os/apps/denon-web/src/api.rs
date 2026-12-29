//! What the page asks, and whether it may.

use crate::auth::{self, Login, Logins, Need, Protect};
use crate::http::{Request, Response, own_host};
use crate::speaker::Speaker;
use serde_json::{Value, json};
use std::sync::{Arc, Mutex};
use std::time::{Duration, Instant};

const COOKIE: &str = "denon";
/// A changed address counts once the page found the speaker there, within this.
const KEEP: Duration = Duration::from_secs(120);
/// "Forgotten" asks for a key at the speaker: not over and over, until somebody happens to press it.
const FORGOT_AGAIN: Duration = Duration::from_secs(90);

pub struct Api<S> {
    pub speaker: Arc<S>,
    logins: Mutex<Logins>,
    trial: Mutex<Option<Trial>>,
    forgot: Mutex<Option<Instant>>,
}

/// An address change not confirmed yet: the settings before it.
struct Trial {
    token: String,
    until: Instant,
    before: Vec<(String, String)>,
}

pub enum Answer {
    Is(Response),
    /// the events of /api/live
    Live,
    /// may send an update: `Api::update`
    Update,
}

/// What `panel` takes from a visitor who may only operate the speaker.
const OPERATE: [&str; 5] = ["volume", "mute", "source", "power", "sleep"];
const PANEL: [&str; 9] =
    ["max", "start", "brightness", "language", "clock", "summer", "zone", "netstandby", "autostandby"];
/// Of denon-bt's: who may pair and whose phones stay is a setting.
const BLUETOOTH: [&str; 5] = ["pairing-on", "pairing-off", "connect", "disconnect", "forget"];
const PRESS: [&str; 3] = ["playpause", "next", "prev"];
pub const LOGS: [&str; 12] = [
    "zd1-linkd",
    "airplay",
    "spotify",
    "radio",
    "bluetooth",
    "snapcast",
    "wifi",
    "ethernet",
    "time",
    "web",
    "ssh",
    "confirm",
];

fn ok(v: Value) -> Response {
    Response::new(200, "application/json", v.to_string()).with("Cache-Control", "no-store")
}
fn no(status: u16, why: &str) -> Response {
    Response::new(status, "application/json", json!({ "error": why }).to_string()).with("Cache-Control", "no-store")
}
fn done(r: Result<(), String>) -> Response {
    match r {
        Ok(()) => ok(json!({})),
        Err(e) => no(400, &e),
    }
}

impl<S: Speaker> Api<S> {
    pub fn new(speaker: Arc<S>) -> Api<S> {
        Api { speaker, logins: Mutex::default(), trial: Mutex::default(), forgot: Mutex::default() }
    }

    /// Whether this visitor may.
    pub fn may(&self, r: &Request, need: Need) -> bool {
        let s = self.speaker.store();
        !s.protect.covers(need) || r.cookie(COOKIE).is_some_and(|t| s.knows(t))
    }

    pub fn answer(&self, r: &Request, now: Instant) -> Answer {
        if !own_host(r.header("host")) {
            return Answer::Is(no(403, "Unbekannte Adresse. Den Lautsprecher über seine IP-Adresse öffnen."));
        }
        let post = match r.method.as_str() {
            "GET" => false,
            // a header no other site's page can send here without asking first, and we never say yes
            "POST" if r.header("x-denon") == "1" => true,
            "POST" => return Answer::Is(no(403, "Anfrage nicht von dieser Seite.")),
            _ => return Answer::Is(no(405, "GET oder POST.")),
        };
        let path = r.path.strip_prefix("/api/").unwrap_or_default();
        let need = match (post, path) {
            (false, "hello") | (true, "login" | "logout" | "forgot" | "keep") => Need::Nothing,
            (false, "live" | "radio") | (true, "do" | "radio") => Need::Operate, // what `do` does is looked at again
            _ => Need::Settings,
        };
        if !self.may(r, need) {
            return Answer::Is(no(401, "Bitte anmelden."));
        }
        if r.upload.is_some() {
            return Answer::Update;
        }
        let body: Value = if r.body.is_empty() {
            json!({})
        } else {
            match serde_json::from_slice(&r.body) {
                Ok(v @ Value::Object(_)) => v,
                _ => return Answer::Is(no(400, "Kein gültiges JSON.")),
            }
        };
        let s = |k: &str| body.get(k).and_then(Value::as_str).unwrap_or_default();
        Answer::Is(match (post, path) {
            (false, "live") => return Answer::Live,
            (false, "hello") => self.hello(r),
            (false, "settings") => {
                let mut v = self.speaker.settings();
                v["protect"] = self.speaker.store().protect.name().into();
                v["password_delivered"] = self.speaker.password_is_delivered().into();
                v["logs"] = LOGS.as_slice().into();
                ok(v)
            }
            (false, "radio") => self.radio(&json!({ "do": "stations" })),
            (true, "radio") => self.radio(&body),
            (false, "scan" | "servers") => match self.speaker.list(path) {
                Ok(v) => ok(v),
                Err(e) => no(503, &e),
            },
            (false, p) if p.starts_with("log/") => match self.log(&p[4..]) {
                Some(t) => Response::new(200, "text/plain; charset=utf-8", t).with("Cache-Control", "no-store"),
                None => no(404, "Dieses Protokoll gibt es nicht."),
            },
            (true, "login") => self.login(s("nonce"), s("proof"), now),
            (true, "logout") => {
                let mut store = self.speaker.store();
                if let Some(t) = r.cookie(COOKIE) {
                    store.drop(t);
                }
                done(self.speaker.save(&store)).with("Set-Cookie", format!("{COOKIE}=; Path=/; Max-Age=0"))
            }
            (true, "forgot") => self.forgot(now),
            (true, "do") => self.operate(r, s("key"), s("value")),
            (true, "set") => done(self.speaker.set(s("key"), s("value"))),
            (true, "address") => self.address(&body, now),
            (true, "keep") => self.keep(s("token")),
            (true, "password") => self.password(s("nonce"), s("proof"), s("hash"), now),
            (true, "protect") => self.protect(r, s("protect")),
            (true, "logout-all") => {
                let mut store = self.speaker.store();
                store.drop_all();
                done(self.speaker.save(&store))
            }
            (true, "restart") => {
                self.speaker.restart();
                ok(json!({}))
            }
            // the version before, or the system as flashed
            (true, "start") => match self.speaker.start_next(s("slot")) {
                Ok(()) => {
                    self.speaker.restart();
                    ok(json!({}))
                }
                Err(_) => no(400, "Dort ist keine Version gespeichert."),
            },
            (true, "reset") => self.reset(s("what")),
            _ => no(404, "Das gibt es hier nicht."),
        })
    }

    /// The answer to an update, and whether to restart into it.
    pub fn update(&self, from: &mut dyn std::io::Read) -> (Response, bool) {
        let e = match self.speaker.update(from) {
            Ok(version) => return (ok(json!({ "version": version })), true),
            Err(e) => e,
        };
        let why = match e.as_str() {
            "file" => "Das ist keine Update-Datei für diesen Lautsprecher.",
            "format" => "Diese Datei ist für eine neuere Firmware gemacht.",
            "kernel" => {
                "Diese Version braucht einen anderen Systemkern. Sie lässt sich nur über die serielle Schnittstelle einspielen."
            }
            "busy" => "Es läuft schon ein Update.",
            "trial" => "Die laufende Version wird noch geprüft. Bitte in ein paar Minuten noch einmal versuchen.",
            "storage" => "Der Lautsprecher kann nichts dauerhaft speichern.",
            _ => "Die Datei kam beschädigt oder unvollständig an. Es läuft weiter die bisherige Version.",
        };
        (no(400, why), false)
    }

    fn hello(&self, r: &Request) -> Response {
        let store = self.speaker.store();
        let settings = self.may(r, Need::Settings);
        ok(json!({
            "name": self.speaker.live().get().get("name"),
            "protect": store.protect.name(),
            "operate": self.may(r, Need::Operate),
            "settings": settings,
            "session": r.cookie(COOKIE).is_some_and(|t| store.knows(t)),
            "delivered": settings && self.speaker.password_is_delivered(),
        }))
    }

    /// Without a proof: the one-time number and how to make the hash. With one: the session.
    fn login(&self, nonce: &str, proof: &str, now: Instant) -> Response {
        let password = self.speaker.password();
        if proof.is_empty() {
            let n = self.speaker.random();
            self.logins.lock().unwrap().start(n.clone(), now);
            return ok(json!({ "nonce": n, "setting": auth::setting(&password) }));
        }
        if let Some(refused) = self.wrong(nonce, proof, now) {
            return refused;
        }
        let token = self.speaker.random();
        let mut store = self.speaker.store();
        store.add(&token);
        done(self.speaker.save(&store))
            .with("Set-Cookie", format!("{COOKIE}={token}; Path=/; Max-Age=31536000; HttpOnly; SameSite=Strict"))
    }

    fn wrong(&self, nonce: &str, proof: &str, now: Instant) -> Option<Response> {
        match self.logins.lock().unwrap().finish(&self.speaker.password(), nonce, proof, now) {
            Login::Ok => None,
            Login::Wrong => Some(no(403, "Das Passwort stimmt nicht.")),
            Login::Later => Some(no(429, "Zu viele Versuche. Bitte kurz warten.")),
        }
    }

    /// Somebody at the speaker says the password may go back to the delivered one.
    fn forgot(&self, now: Instant) -> Response {
        {
            let mut last = self.forgot.lock().unwrap();
            if last.is_some_and(|t| now < t + FORGOT_AGAIN) {
                return no(429, "Gerade schon versucht. Bitte eine Minute warten.");
            }
            *last = Some(now);
        }
        if !self.speaker.pressed() {
            return no(403, "Am Lautsprecher wurde nichts gedrückt.");
        }
        *self.forgot.lock().unwrap() = None;
        let mut store = self.speaker.store();
        store.drop_all();
        done(self.speaker.set_password(None).and_then(|()| self.speaker.save(&store)))
    }

    /// A new password: with the old one's proof, session or not.
    fn password(&self, nonce: &str, proof: &str, hash: &str, now: Instant) -> Response {
        if !auth::is_hash(hash) {
            return no(400, "Kein gültiges neues Passwort.");
        }
        if let Some(refused) = self.wrong(nonce, proof, now) {
            return refused;
        }
        let token = self.speaker.random();
        let mut store = self.speaker.store();
        store.drop_all(); // whoever knew the old one
        store.add(&token);
        done(self.speaker.set_password(Some(hash)).and_then(|()| self.speaker.save(&store)))
            .with("Set-Cookie", format!("{COOKIE}={token}; Path=/; Max-Age=31536000; HttpOnly; SameSite=Strict"))
    }

    fn protect(&self, r: &Request, what: &str) -> Response {
        let mut store = self.speaker.store();
        let Some(p) = Protect::parse(what) else { return no(400, "off, settings oder all.") };
        // or whoever switches it on is the first to stand outside
        if p != Protect::Off && !r.cookie(COOKIE).is_some_and(|t| store.knows(t)) {
            return no(401, "Bitte zuerst anmelden.");
        }
        store.protect = p;
        done(self.speaker.save(&store))
    }

    fn operate(&self, r: &Request, key: &str, value: &str) -> Response {
        // one line of plain words: nothing in it may start another
        if value.len() > 16 || !value.bytes().all(|b| b.is_ascii_alphanumeric() || b"-:".contains(&b)) {
            return no(400, "Kein gültiger Wert.");
        }
        let line = match key {
            "press" if PRESS.contains(&value) => format!("press {value}"),
            "bluetooth" if BLUETOOTH.contains(&value) => {
                if !self.may(r, Need::Settings) {
                    return no(401, "Bitte anmelden.");
                }
                return done(self.speaker.bluetooth(&value.replace('-', " ")));
            }
            k if OPERATE.contains(&k) => format!("panel {k} {value}"),
            k if PANEL.contains(&k) => {
                if !self.may(r, Need::Settings) {
                    return no(401, "Bitte anmelden.");
                }
                format!("panel {k} {value}")
            }
            _ => return no(400, "Diesen Befehl gibt es nicht."),
        };
        done(self.speaker.say(&line))
    }

    /// The stations are everybody's who may operate the speaker, as the volume is.
    fn radio(&self, command: &Value) -> Response {
        let v = match self.speaker.radio(command) {
            Ok(v) => v,
            Err(e) => return no(503, &e),
        };
        match v["error"].as_str() {
            None => ok(v),
            Some(e) => no(
                400,
                match e {
                    "unknown" => "Diesen Sender gibt es nicht mehr.",
                    "none" => "Noch kein Sender gespeichert.",
                    "full" => "Mehr als 100 Sender lassen sich nicht speichern.",
                    "address" => "Das ist keine gültige Adresse für einen Sender.",
                    "name" => "Der Name fehlt.",
                    "storage" => "Der Lautsprecher kann es nicht speichern.",
                    _ => "Diesen Befehl gibt es nicht.",
                },
            ),
        }
    }

    /// An interface's address, all of it at once and on trial: a slip must not cost the way back in.
    fn address(&self, body: &Value, now: Instant) -> Response {
        let s = |k: &str| body.get(k).and_then(Value::as_str).unwrap_or_default();
        let iface = s("iface");
        if !matches!(iface, "eth" | "wifi") {
            return no(400, "eth oder wifi.");
        }
        let mut trial = self.trial.lock().unwrap();
        if trial.is_some() {
            return no(429, "Eine Änderung wartet noch auf ihre Bestätigung.");
        }
        let keys = ["address", "gateway", "dns", "mode"].map(|k| (k, format!("{iface}.{k}")));
        if s("mode") == "static" && s("address").is_empty() {
            return no(400, "Eine feste Adresse fehlt.");
        }
        let before: Vec<_> = keys.iter().map(|(_, key)| (key.clone(), self.speaker.stored(key))).collect();
        for (k, key) in &keys {
            if let Err(e) = self.speaker.set(key, s(k)) {
                self.put_back(&before);
                return no(400, &e);
            }
        }
        let token = self.speaker.random();
        *trial = Some(Trial { token: token.clone(), until: now + KEEP, before });
        ok(json!({ "token": token, "seconds": KEEP.as_secs() }))
    }

    fn keep(&self, token: &str) -> Response {
        let mut trial = self.trial.lock().unwrap();
        match &*trial {
            Some(t) if t.token == token => *trial = None,
            _ => return no(404, "Keine Änderung wartet auf diese Bestätigung."),
        }
        ok(json!({}))
    }

    fn put_back(&self, before: &[(String, String)]) {
        for (k, v) in before {
            let _ = self.speaker.set(k, v);
        }
    }

    /// Once a second or so.
    pub fn tick(&self, now: Instant) {
        let mut trial = self.trial.lock().unwrap();
        if let Some(t) = trial.take_if(|t| now >= t.until) {
            self.put_back(&t.before);
        }
    }

    fn reset(&self, what: &str) -> Response {
        if !matches!(what, "settings" | "all") {
            return no(400, "settings oder all.");
        }
        let _ = self.speaker.say("panel defaults");
        done(self.speaker.set("reset", what))
    }

    fn log(&self, name: &str) -> Option<String> {
        LOGS.contains(&name).then(|| self.speaker.log(name))?
    }
}
