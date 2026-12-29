use crate::api::{Answer, Api};
use crate::auth::{self, Login, Logins, Store};
use crate::http::{Request, own_host};
use crate::{file, speaker};
use fake::Fake;
use serde_json::{Value, json};
use std::io::Read;
use std::sync::Arc;
use std::time::{Duration, Instant};

#[path = "../examples/demo/fake.rs"]
mod fake;

fn request(method: &str, path: &str, more: &str, body: &str) -> Request {
    let r =
        format!("{method} {path} HTTP/1.1\r\nHost: 192.0.2.20\r\n{more}Content-Length: {}\r\n\r\n{body}", body.len());
    Request::read(&mut r.as_bytes()).unwrap_or_else(|e| panic!("{e}"))
}

struct Page {
    api: Api<Fake>,
    cookie: String,
    now: Instant,
}

impl Page {
    fn new() -> Page {
        Page { api: Api::new(Arc::new(Fake::new())), cookie: String::new(), now: Instant::now() }
    }
    fn ask(&mut self, r: &Request) -> (u16, Value) {
        let Answer::Is(a) = self.api.answer(r, self.now) else { return (200, Value::Null) };
        for (n, v) in &a.headers {
            if *n == "Set-Cookie" {
                self.cookie = v.split(';').next().unwrap().into();
            }
        }
        (a.status, serde_json::from_slice(&a.body).unwrap_or_default())
    }
    fn get(&mut self, path: &str) -> (u16, Value) {
        let r = request("GET", &format!("/api/{path}"), &format!("Cookie: a=b; {}\r\n", self.cookie), "");
        self.ask(&r)
    }
    fn post(&mut self, path: &str, body: Value) -> (u16, Value) {
        let more = format!("X-Denon: 1\r\nCookie: {}\r\n", self.cookie);
        let r = request("POST", &format!("/api/{path}"), &more, &body.to_string());
        self.ask(&r)
    }
    fn proof(&mut self, hash: &str) -> Value {
        let nonce = self.post("login", json!({})).1["nonce"].as_str().unwrap().to_string();
        json!({ "nonce": nonce, "proof": zd1_text::hex(&auth::hmac(hash.as_bytes(), nonce.as_bytes())) })
    }
    fn login(&mut self) -> u16 {
        let hash = speaker::Speaker::password(&*self.api.speaker);
        let p = self.proof(&hash);
        self.post("login", p).0
    }
    fn stored(&self, key: &str) -> String {
        speaker::Speaker::stored(&*self.api.speaker, key)
    }
}

const NEW: &str = "$5$abcdefgh$3.WTT6Ryf9WkE806K0AU5Dsqxrn7EmWZE9i4zX23xo5";

#[test]
fn hmac_is_the_standards() {
    // RFC 4231, cases 2 and 6
    let two = auth::hmac(b"Jefe", b"what do ya want for nothing?");
    assert_eq!(zd1_text::hex(&two), "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843");
    let six = auth::hmac(&[0xAA; 131], b"Test Using Larger Than Block-Size Key - Hash Key First");
    assert_eq!(zd1_text::hex(&six), "60e431591ee0b67f0d8a26aacbf5b77f8e0bc6213728c5140546040f0ee37f54");
}

#[test]
fn only_this_speakers_names() {
    for h in ["192.0.2.20", "192.0.2.20:80", "denon-cocoon-01.local", "denon", "[fe80::1]:80", "x.fritz.box"] {
        assert!(own_host(h), "{h}");
    }
    for h in ["", "example.com", "192.0.2.20.example.com", "local.example.com:80", "[x]"] {
        assert!(!own_host(h), "{h}");
    }
}

#[test]
fn requests_have_limits() {
    let read = |s: &str| Request::read(&mut s.as_bytes()).err();
    assert_eq!(read("GET / HTTP/1.1\r\n"), Some(0), "cut off");
    assert_eq!(read("GET /\r\n\r\n"), Some(400));
    assert_eq!(read("POST / HTTP/1.1\r\nContent-Length: 99999\r\n\r\n"), Some(413));
    assert_eq!(read("POST / HTTP/1.1\r\nContent-Length: -1\r\n\r\n"), Some(400));
    assert_eq!(read("POST / HTTP/1.1\r\nTransfer-Encoding: chunked\r\n\r\n"), Some(411));
    assert_eq!(read(&format!("GET / HTTP/1.1\r\nA: {}\r\n\r\n", "x".repeat(20_000))), Some(431));
}

#[test]
fn operating_is_free_settings_are_not() {
    let mut p = Page::new();
    assert_eq!(p.post("do", json!({ "key": "volume", "value": "20" })).0, 200);
    assert_eq!(p.post("do", json!({ "key": "max", "value": "20" })).0, 401);
    for (get, path) in [
        (true, "settings"),
        (true, "scan"),
        (true, "log/web"),
        (false, "set"),
        (false, "reset"),
        (false, "restart"),
        (false, "protect"),
        (false, "address"),
    ] {
        let s = if get { p.get(path).0 } else { p.post(path, json!({})).0 };
        assert_eq!(s, 401, "{path}");
    }
    assert_eq!(p.login(), 200);
    assert_eq!(p.get("settings").0, 200);
    assert_eq!(p.post("do", json!({ "key": "max", "value": "20" })).0, 200);
    assert_eq!(*p.api.speaker.said.lock().unwrap(), ["panel volume 20", "panel max 20"]);
    assert_eq!(p.post("logout", json!({})).0, 200);
    p.cookie = String::new();
    assert_eq!(p.get("settings").0, 401);
}

#[test]
fn everything_protected() {
    let mut p = Page::new();
    p.login();
    assert_eq!(p.post("protect", json!({ "protect": "all" })).0, 200);
    let mine = std::mem::take(&mut p.cookie);
    assert_eq!(p.get("live").0, 401);
    assert_eq!(p.post("do", json!({ "key": "volume", "value": "99" })).0, 401);
    assert_eq!(p.get("hello").1["operate"], false);
    p.cookie = mine;
    assert_eq!(p.post("protect", json!({ "protect": "off" })).0, 200);
    p.cookie = String::new();
    assert_eq!(p.get("settings").0, 200);
    assert_eq!(p.post("protect", json!({ "protect": "all" })).0, 401, "nobody shuts themselves out");
}

#[test]
fn not_from_another_site() {
    let mut p = Page::new();
    let body = r#"{"key":"volume","value":"99"}"#;
    assert_eq!(p.ask(&request("POST", "/api/do", "", body)).0, 403, "a form elsewhere has no header of ours");
    let r = format!(
        "POST /api/do HTTP/1.1\r\nHost: evil.example.com\r\nX-Denon: 1\r\nContent-Length: {}\r\n\r\n{body}",
        body.len()
    );
    assert_eq!(p.ask(&Request::read(&mut r.as_bytes()).ok().unwrap()).0, 403);
    assert!(p.api.speaker.said.lock().unwrap().is_empty());
}

#[test]
fn a_value_is_one_plain_word() {
    let mut p = Page::new();
    for v in ["1\npanel max 99", "1 2", "", "ü", "12345678901234567"] {
        let s = p.post("do", json!({ "key": "volume", "value": v })).0;
        assert!(s == 400 || v.is_empty(), "{v:?}");
    }
    assert_eq!(p.post("do", json!({ "key": "press", "value": "reset" })).0, 400);
    assert_eq!(p.post("do", json!({ "key": "defaults", "value": "x" })).0, 400);
}

#[test]
fn logins() {
    let t = Instant::now();
    let s = Duration::from_secs;
    let good = |n: &str| zd1_text::hex(&auth::hmac(NEW.as_bytes(), n.as_bytes()));
    let mut l = Logins::default();
    l.start("n1".into(), t);
    assert_eq!(l.finish(NEW, "n1", &good("n1"), t), Login::Ok);
    assert_eq!(l.finish(NEW, "n1", &good("n1"), t), Login::Wrong, "once");
    l.start("n2".into(), t);
    assert_eq!(l.finish(NEW, "n2", &good("n2"), t + s(121)), Login::Wrong, "too old");
    for _ in 0..3 {
        assert_eq!(l.finish(NEW, "x", "", t + s(200)), Login::Wrong);
    }
    l.start("n3".into(), t + s(200));
    assert_eq!(l.finish(NEW, "n3", &good("n3"), t + s(201)), Login::Later);
    assert_eq!(l.finish(NEW, "n3", &good("n3"), t + s(206)), Login::Ok);
}

#[test]
fn a_new_password() {
    let mut p = Page::new();
    p.login();
    let old = p.cookie.clone();
    assert_eq!(p.post("password", json!({ "nonce": "x", "proof": "y", "hash": NEW })).0, 403, "the old one first");
    let delivered = speaker::Speaker::password(&*p.api.speaker);
    for bad in ["", "denon", "$5$$", "$1$abcdefgh$x", "$5$abcdefgh$:\nroot2::"] {
        let mut b = p.proof(&delivered);
        b["hash"] = bad.into();
        assert_eq!(p.post("password", b).0, 400, "{bad:?}");
    }
    let mut b = p.proof(&delivered);
    b["hash"] = NEW.into();
    assert_eq!(p.post("password", b).0, 200);
    assert_eq!(p.api.speaker.password.lock().unwrap().as_deref(), Some(NEW));
    assert_eq!(p.get("settings").0, 200, "whoever changed it stays");
    p.cookie = old;
    assert_eq!(p.get("settings").0, 401, "the others don't");
    assert_eq!(p.login(), 200);
}

#[test]
fn forgotten() {
    let mut p = Page::new();
    *p.api.speaker.password.lock().unwrap() = Some(NEW.into());
    *p.api.speaker.at_the_speaker.lock().unwrap() = false;
    assert_eq!(p.post("forgot", json!({})).0, 403);
    assert_eq!(p.post("forgot", json!({})).0, 429, "not until somebody happens to press it");
    assert!(p.api.speaker.password.lock().unwrap().is_some());
    *p.api.speaker.at_the_speaker.lock().unwrap() = true;
    p.now += Duration::from_secs(91);
    assert_eq!(p.post("forgot", json!({})).0, 200);
    assert!(p.api.speaker.password.lock().unwrap().is_none());
}

#[test]
fn an_address_is_on_trial() {
    let mut p = Page::new();
    p.login();
    let new =
        json!({ "iface": "wifi", "mode": "static", "address": "192.0.2.9/24", "gateway": "192.0.2.1", "dns": "" });
    assert_eq!(p.post("address", new.clone()).0, 200);
    assert_eq!(p.stored("wifi.mode"), "static");
    assert_eq!(p.post("address", new.clone()).0, 429, "one at a time");
    p.api.tick(p.now + Duration::from_secs(119));
    assert_eq!(p.stored("wifi.address"), "192.0.2.9/24");
    p.api.tick(p.now + Duration::from_secs(120));
    assert_eq!((p.stored("wifi.mode"), p.stored("wifi.address")), ("dhcp".into(), "".into()), "back");

    let token = p.post("address", new).1["token"].clone();
    assert_eq!(p.post("keep", json!({ "token": "0" })).0, 404);
    p.cookie = String::new(); // the new address: the browser has no session there
    assert_eq!(p.post("keep", json!({ "token": token })).0, 200);
    p.api.tick(p.now + Duration::from_secs(500));
    assert_eq!(p.stored("wifi.mode"), "static");
    p.login();
    let bad = json!({ "iface": "eth", "mode": "static", "address": "192.0.2.9/24", "gateway": "refused" });
    assert_eq!(p.post("address", bad).0, 400);
    assert_eq!(p.stored("eth.address"), "", "all or nothing");
}

#[test]
fn sessions_are_kept_but_not_readable() {
    let mut s = Store::parse("");
    (0..30).for_each(|i| s.add(&format!("t{i}")));
    let s = Store::parse(&s.text());
    assert!(s.knows("t29") && s.knows("t6") && !s.knows("t5"), "the newest 24");
    assert!(!s.text().contains("t29"));
}

#[test]
fn files() {
    let a = file(&request("GET", "/", "", ""));
    assert_eq!(a.status, 200);
    let tag = &a.headers.iter().find(|h| h.0 == "ETag").unwrap().1;
    assert_eq!(file(&request("GET", "/", &format!("If-None-Match: {tag}\r\n"), "")).status, 304);
    assert_eq!(file(&request("GET", "/../etc/shadow", "", "")).status, 302);
}

#[test]
fn pairing_a_phone_is_a_setting() {
    let mut p = Page::new();
    let ask = |v: &str| json!({ "key": "bluetooth", "value": v });
    assert_eq!(p.post("do", ask("pairing-on")).0, 401);
    p.login();
    assert_eq!(p.post("do", ask("pairing-on")).0, 200);
    assert_eq!(p.post("do", ask("name")).0, 400);
    assert_eq!(*p.api.speaker.said.lock().unwrap(), ["bluetooth pairing on"]);
    assert_eq!(p.post("do", json!({ "key": "source", "value": "bluetooth" })).0, 200);
}

#[test]
fn the_stations_belong_to_who_operates() {
    let mut p = Page::new();
    let a = json!({ "do": "add", "station": { "name": "Eins\nZwei", "url": "http://192.0.2.9/eins" } });
    let (status, v) = p.post("radio", a);
    assert_eq!((status, &v["station"]["name"], &v["station"]["preset"]), (200, &json!("Eins Zwei"), &json!(1)));
    assert_eq!(p.get("radio").1["stations"][0]["url"], "http://192.0.2.9/eins");
    assert_eq!(p.api.speaker.live.get()["radio"]["stations"], 1, "an open page looks again");
    let (status, v) = p.post("radio", json!({ "do": "remove", "id": 1 }));
    assert_eq!((status, v), (200, json!({ "ok": true })));
    assert_eq!(
        p.post("radio", json!({ "do": "play", "id": 1 })),
        (400, json!({ "error": "Diesen Sender gibt es nicht mehr." }))
    );
    assert_eq!(p.post("radio", json!({ "do": "add", "station": { "url": "javascript:alert(1)" } })).0, 400);
    p.login();
    p.post("protect", json!({ "protect": "all" }));
    p.cookie.clear();
    assert_eq!((p.get("radio").0, p.post("radio", json!({ "do": "stop" })).0), (401, 401));
}

/// An update as a browser sends it, `cut` bytes too short: the answer, whether it restarts.
fn send(p: &mut Page, version: &str, cut: usize) -> (u16, Value, bool) {
    let system = vec![b'x'; 9000];
    let body = [format!("DSD501-SYSTEM 1 {version} k {} sha\n", system.len()).as_bytes(), &system].concat();
    let head = format!(
        "POST /api/update HTTP/1.1\r\nHost: 192.0.2.20\r\nX-Denon: 1\r\nCookie: {}\r\nContent-Length: {}\r\n\r\n",
        p.cookie,
        body.len()
    );
    let all = [head.as_bytes(), &body[..body.len() - cut], b"and what isn't ours"].concat();
    let mut s = all.as_slice();
    let r = Request::read(&mut s).unwrap();
    assert!(r.body.len() < 2048, "the file isn't read into memory");
    match p.api.answer(&r, p.now) {
        Answer::Update => {
            let cut_off = &mut s.take((body.len() - cut - r.body.len()) as u64);
            let (a, restart) = p.api.update(&mut crate::http::Upload::new(&r, cut_off));
            (a.status, serde_json::from_slice(&a.body).unwrap(), restart)
        }
        Answer::Is(a) => (a.status, serde_json::from_slice(&a.body).unwrap(), false),
        Answer::Live => panic!(),
    }
}

#[test]
fn an_update() {
    let mut p = Page::new();
    assert_eq!(send(&mut p, "v2", 0).0, 401, "whoever may change the settings");
    assert_eq!(p.login(), 200);
    let (status, v, restart) = send(&mut p, "v2", 0);
    assert_eq!((status, v["version"].as_str(), restart), (200, Some("v2"), true));
    speaker::Speaker::restart(&*p.api.speaker);
    assert_eq!(p.get("settings").1["system"]["running"], "a");
    let (status, v, restart) = send(&mut p, "v3", 100);
    assert_eq!((status, restart), (400, false));
    assert!(v["error"].as_str().unwrap().contains("unvollständig"));
    assert_eq!(p.post("start", json!({ "slot": "b" })).0, 400, "nothing there");
    assert_eq!(p.post("start", json!({ "slot": "rescue" })).0, 200);
    assert_eq!(p.get("settings").1["system"]["running"], "rescue");
    // no other request brings a file
    let long = "POST /api/set HTTP/1.1\r\nContent-Length: 9000\r\n\r\n";
    assert_eq!(Request::read(&mut long.as_bytes()).err(), Some(413));
}
