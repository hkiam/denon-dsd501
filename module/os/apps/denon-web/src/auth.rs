//! Who may do what. The speaker has one password: SSH's (root, `/etc/shadow`) and this page's; `denon` until somebody
//! changes it. It is kept as the system's own hash (sha256-crypt), and never crosses the network: the page makes the same
//! hash from what is typed and proves with it that it knows the password (an HMAC over a one-time number). What the page
//! asks it for is a setting: everything, the settings (as delivered), or nothing.
//!
//! What this can't do without a certificate: keep somebody who can already read the home network's traffic from taking
//! over a session. firmware/webui-plan.md in the project says so too.

use sha2::{Digest, Sha256};
use std::time::{Duration, Instant};

/// Sessions kept, on the data partition too: a phone stays logged in over a restart. The oldest goes first.
const SESSIONS: usize = 24;
const NONCES: usize = 16;
const NONCE_FOR: Duration = Duration::from_secs(120);
/// This many wrong ones, then one try each [`SLOW`].
const FREE_TRIES: u32 = 5;
const SLOW: Duration = Duration::from_secs(5);

#[derive(Clone, Copy, Debug, PartialEq, Eq, PartialOrd, Ord)]
pub enum Need {
    Nothing,
    /// to operate the speaker
    Operate,
    /// its settings
    Settings,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Protect {
    Off,
    Settings,
    All,
}

impl Protect {
    pub fn parse(s: &str) -> Option<Protect> {
        match s {
            "off" => Some(Protect::Off),
            "settings" => Some(Protect::Settings),
            "all" => Some(Protect::All),
            _ => None,
        }
    }
    pub fn name(self) -> &'static str {
        match self {
            Protect::Off => "off",
            Protect::Settings => "settings",
            Protect::All => "all",
        }
    }
    pub fn covers(self, need: Need) -> bool {
        match self {
            Protect::Off => false,
            Protect::Settings => need == Need::Settings,
            Protect::All => need != Need::Nothing,
        }
    }
}

/// The page's own file: `protect=...`, a `session=HASH` a line, the oldest first.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Store {
    pub protect: Protect,
    sessions: Vec<String>,
}

impl Store {
    pub fn parse(text: &str) -> Store {
        let mut s = Store { protect: Protect::Settings, sessions: Vec::new() };
        for (k, v) in text.lines().filter_map(|l| l.split_once('=')) {
            match k {
                "protect" => s.protect = Protect::parse(v).unwrap_or(s.protect),
                "session" => s.sessions.push(v.into()),
                _ => {}
            }
        }
        s
    }
    pub fn text(&self) -> String {
        let sessions: String = self.sessions.iter().map(|s| format!("session={s}\n")).collect();
        format!("protect={}\n{sessions}", self.protect.name())
    }
    /// Whether `token` is one of ours.
    pub fn knows(&self, token: &str) -> bool {
        let h = hash(token);
        self.sessions.iter().any(|s| same(s.as_bytes(), h.as_bytes()))
    }
    pub fn add(&mut self, token: &str) {
        self.sessions.push(hash(token));
        let over = self.sessions.len().saturating_sub(SESSIONS);
        self.sessions.drain(..over);
    }
    pub fn drop(&mut self, token: &str) {
        let h = hash(token);
        self.sessions.retain(|s| *s != h);
    }
    /// Everybody logs in again.
    pub fn drop_all(&mut self) {
        self.sessions.clear();
    }
}

fn hash(token: &str) -> String {
    zd1_text::hex(&Sha256::digest(token.as_bytes()))
}

/// Compared without telling by the time how much is right.
fn same(a: &[u8], b: &[u8]) -> bool {
    a.len() == b.len() && a.iter().zip(b).fold(0, |d, (x, y)| d | (x ^ y)) == 0
}

pub fn hmac(key: &[u8], text: &[u8]) -> [u8; 32] {
    let mut k = [0u8; 64];
    if key.len() > 64 {
        k[..32].copy_from_slice(&Sha256::digest(key));
    } else {
        k[..key.len()].copy_from_slice(key);
    }
    let inner = Sha256::new().chain_update(k.map(|b| b ^ 0x36)).chain_update(text).finalize();
    Sha256::new().chain_update(k.map(|b| b ^ 0x5C)).chain_update(inner).finalize().into()
}

/// `$5$SALT$` or `$5$rounds=N$SALT$` of a sha256-crypt hash: what the page needs to make the same one.
pub fn setting(hash: &str) -> Option<&str> {
    is_hash(hash).then(|| &hash[..=hash.rfind('$').unwrap_or(0)])
}

/// A sha256-crypt hash as the page makes them. The system takes others too (none at all: no password): not from here.
pub fn is_hash(h: &str) -> bool {
    let Some(rest) = h.strip_prefix("$5$") else { return false };
    let rest = match rest.strip_prefix("rounds=") {
        Some(r) => match r.split_once('$') {
            Some((n, r)) if n.parse::<u32>().is_ok_and(|n| (1000..=20_000).contains(&n)) => r,
            _ => return false,
        },
        None => rest,
    };
    let plain = |s: &str| s.bytes().all(|b| b.is_ascii_alphanumeric() || b"./".contains(&b));
    matches!(rest.split_once('$'), Some((salt, sum)) if (8..=16).contains(&salt.len()) && plain(salt) && sum.len() == 43 && plain(sum))
}

/// The logins under way.
#[derive(Default)]
pub struct Logins {
    nonces: Vec<(String, Instant)>,
    wrong: u32,
    last_wrong: Option<Instant>,
}

#[derive(Debug, PartialEq, Eq)]
pub enum Login {
    Ok,
    Wrong,
    /// too many wrong ones: not even looked at
    Later,
}

impl Logins {
    /// `nonce`: fresh, from the system's random numbers.
    pub fn start(&mut self, nonce: String, now: Instant) {
        self.nonces.retain(|n| now < n.1 + NONCE_FOR);
        let over = (self.nonces.len() + 1).saturating_sub(NONCES);
        self.nonces.drain(..over);
        self.nonces.push((nonce, now));
    }

    /// `proof`: HMAC-SHA256 of the nonce with the password's hash, in hex.
    pub fn finish(&mut self, password: &str, nonce: &str, proof: &str, now: Instant) -> Login {
        if self.wrong >= FREE_TRIES && self.last_wrong.is_some_and(|t| now < t + SLOW) {
            return Login::Later;
        }
        let known = self.nonces.iter().position(|n| n.0 == nonce && now < n.1 + NONCE_FOR);
        if let Some(i) = known {
            self.nonces.remove(i); // once
            let want = zd1_text::hex(&hmac(password.as_bytes(), nonce.as_bytes()));
            if same(want.as_bytes(), proof.as_bytes()) {
                *self = Logins { nonces: std::mem::take(&mut self.nonces), ..Logins::default() };
                return Login::Ok;
            }
        }
        self.wrong += 1;
        self.last_wrong = Some(now);
        Login::Wrong
    }
}
