//! WPS, push button: what wpa_supplicant's events mean, and the network they bring as `wifi.add` takes it. The network's
//! key is in there: nothing here logs an event or a network.

use hmac::{Hmac, KeyInit, Mac};
use sha1::Sha1;

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Outcome {
    /// a network came and is kept
    Joined,
    /// nobody pressed the router's within the 2 min
    TimedOut,
    Failed,
    /// taken back, at the speaker
    Stopped,
}

/// The supplicant's own end of it, if this event is one.
pub fn over(event: &str) -> Option<Outcome> {
    match event.split(' ').next()? {
        "WPS-SUCCESS" => Some(Outcome::Joined),
        "WPS-TIMEOUT" => Some(Outcome::TimedOut),
        // two routers at once: whose it is can't be told
        "WPS-FAIL" | "WPS-OVERLAP-DETECTED" => Some(Outcome::Failed),
        _ => None,
    }
}

/// The network in a `WPS-CRED-RECEIVED HEX` event, as `wifi.add` takes it; Err: why not.
pub fn network(event: &str) -> Option<Result<String, &'static str>> {
    let hex = event.strip_prefix("WPS-CRED-RECEIVED ")?;
    Some(zd1_text::unhex(hex.trim()).ok_or("no credential in it").and_then(|b| credential(&b)))
}

const CREDENTIAL: u16 = 0x100E;
const AUTH: u16 = 0x1003;
const KEY: u16 = 0x1027;
const SSID: u16 = 0x1045;
const OPEN: u16 = 0x0001;
const WPA2_PSK: u16 = 0x0020;

/// An attribute in `b`: type and length, 2 bytes each, big endian, then the value.
fn attribute(mut b: &[u8], want: u16) -> Option<&[u8]> {
    while let [t0, t1, l0, l1, rest @ ..] = b {
        let (v, next) = rest.split_at_checked(usize::from(u16::from_be_bytes([*l0, *l1])))?;
        if u16::from_be_bytes([*t0, *t1]) == want {
            return Some(v);
        }
        b = next;
    }
    None
}

fn credential(b: &[u8]) -> Result<String, &'static str> {
    let c = attribute(b, CREDENTIAL).unwrap_or(b);
    let ssid = attribute(c, SSID).and_then(|s| std::str::from_utf8(s).ok()).filter(|s| !s.is_empty());
    let ssid = ssid.ok_or("no network name, or not one we can keep")?;
    let auth = attribute(c, AUTH).and_then(|a| Some(u16::from_be_bytes(a.try_into().ok()?))).unwrap_or(0);
    if auth & WPA2_PSK != 0 {
        let key = attribute(c, KEY).unwrap_or_default();
        let key = key.strip_suffix(&[0]).unwrap_or(key); // some routers count the C string's end
        let psk = match key.len() {
            64 if key.iter().all(u8::is_ascii_hexdigit) => String::from_utf8_lossy(key).to_ascii_lowercase(),
            8..=63 => zd1_text::hex(&psk(key, ssid.as_bytes())),
            _ => return Err("its key has no length a WPA2 key has"),
        };
        Ok(format!("wpa2 {psk} {ssid}"))
    } else if auth == OPEN {
        Ok(format!("open {ssid}"))
    } else {
        Err("neither WPA2 with a password nor open")
    }
}

/// WPA2's key of a passphrase: PBKDF2-HMAC-SHA1, 4096 rounds, 32 bytes.
pub fn psk(passphrase: &[u8], ssid: &[u8]) -> [u8; 32] {
    let mac = Hmac::<Sha1>::new_from_slice(passphrase).expect("HMAC takes any key");
    let mut out = [0u8; 32];
    for (i, block) in out.chunks_mut(20).enumerate() {
        let first = mac.clone().chain_update(ssid).chain_update([0, 0, 0, i as u8 + 1]);
        let mut u = first.finalize().into_bytes();
        let mut sum = u;
        for _ in 1..4096 {
            u = mac.clone().chain_update(u).finalize().into_bytes();
            sum.iter_mut().zip(&u).for_each(|(s, u)| *s ^= u);
        }
        block.copy_from_slice(&sum[..block.len()]);
    }
    out
}
