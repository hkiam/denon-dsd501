//! What the module knows and tells a host as records (docs/module/settings.md): State, Scan, Networks, Servers,
//! Pairings, Controllers; and the threads that keep what they need at hand, so the link never waits. Shared by
//! zd1-linkd (our MCU firmware) and denon-linkd (the Denon DSD-501's stock PIC).

use std::sync::{Arc, Mutex};
use std::time::Duration;
use zd1_hostlink::codec::{self, Val};
use zd1_hostlink::{Slot, WifiSecurity};
use zd1_net::Iface;
use zd1_net::wpa::{Network, Watch, WifiState};
use zd1_sys::OsRelease;
use zd1_text::cut;

#[derive(Clone, Default, PartialEq)]
pub struct Net {
    pub eth: String,
    pub wifi: String,
    pub eth_link: bool,
}

impl Net {
    /// The address the MCU is told (0x38) and the receivers' `net up`, empty for no network: the wired one with a cable
    /// in and a lease, else the Wi-Fi's, else the wired link-local one (a computer on the cable, no DHCP server). eth0
    /// keeps its fallback 169.254.1.1 without a cable too: that alone is no network.
    pub fn ip(&self) -> &str {
        let wired = if self.eth_link { self.eth.as_str() } else { "" };
        if !wired.is_empty() && !wired.starts_with("169.254.") {
            wired
        } else if !self.wifi.is_empty() {
            &self.wifi
        } else {
            wired
        }
    }
}

/// Each interface's IPv4 address (eth0, wlan0), and whether the wired link is up.
pub fn net_state() -> Net {
    let iface = |name| Iface::open(name).ok();
    let ip = |name| iface(name).and_then(|i| i.ipv4()).map(|a| a.to_string()).unwrap_or_default();
    Net { eth: ip("eth0"), wifi: ip("wlan0"), eth_link: iface("eth0").is_some_and(|i| i.carrier()) }
}

/// "zd1-os VERSION KIND" from /etc/os-release (the commit; release, debug or rescue).
pub fn os_ident() -> String {
    let r = OsRelease::read("/etc/os-release");
    format!("zd1-os {} {}", r.get("VERSION_ID"), r.get("VARIANT_ID"))
}

pub fn mtime(p: &str) -> Option<std::time::SystemTime> {
    std::fs::metadata(p).and_then(|m| m.modified()).ok()
}

pub fn cstr(s: &str) -> Vec<u8> {
    let mut v = s.as_bytes().to_vec();
    v.push(0);
    v
}

/// A list record's entries, as many as fit one notification (its length prefixes counted).
pub fn fit(entries: Vec<Vec<u8>>) -> Vec<Vec<u8>> {
    let mut size = 0;
    entries
        .into_iter()
        .take_while(|e| {
            size += 2 + e.len();
            size <= zd1_link::NOTE_MAX
        })
        .collect()
}

/// A network as a `ScanEntry` (the SSID cut to the field's 32 bytes; the signal as -dBm).
pub fn scan_entry(n: &Network) -> Result<Vec<u8>, codec::Error> {
    let ssid = String::from_utf8_lossy(&n.ssid);
    codec::encode(
        "ScanEntry",
        &[
            ("ssid", Val::from(cut(&ssid, 32))),
            ("signal", Val::N((-n.level).clamp(0, 255) as u32)),
            ("security", Val::N(n.security().value() as u32)),
        ],
    )
}

/// A setting's value as a host reads it (secrets shown as "(set)"), the keys for `?`, empty for an action, or `!` and
/// why.
pub fn setting_value(key: &str) -> String {
    if key == "?" {
        zd1_settings::fields().chain(zd1_hostlink::actions()).map(|f| f.key()).collect::<Vec<_>>().join(" ")
    } else if zd1_settings::action(key).is_some() {
        String::new() // an action: no state of its own
    } else {
        zd1_settings::get(key).map(|v| zd1_settings::shown(key, &v)).unwrap_or_else(|| format!("!no setting {key}"))
    }
}

/// The Controllers record: the clients paired over the network, the oldest first.
pub fn controllers() -> Vec<u8> {
    let e: Vec<Vec<u8>> = zd1_settings::controllers()
        .iter()
        .filter_map(|c| {
            codec::encode(
                "Controller",
                &[
                    ("id", Val::from(c.id())),
                    ("name", Val::from(cut(&c.name, 32))),
                    ("since", Val::from(cut(&c.since, 16))),
                ],
            )
            .ok()
        })
        .collect();
    codec::encode_list(&fit(e))
}

/// Both slots' stamps, kept by a thread: every 5 s from their records (zd1-slot's: cheap), since more than one program
/// changes a slot (zd1-update, zd1-netd's update, the rescue's self-install, zd1-slot erase), and one that fails or
/// stops leaves no restart behind it [HW 2026-11-20: a network update stopped midway emptied slot A, and the State
/// record still said what it had held]. A slot without a record is mounted to read it once (seconds of JFFS2 scan:
/// in this thread, never the link's).
pub fn watch_stamps() -> Arc<Mutex<[String; 2]>> {
    let stamps = Arc::new(Mutex::new([String::new(), String::new()]));
    let into = stamps.clone();
    std::thread::spawn(move || {
        loop {
            let s = [zd1_slot::Slot::A, zd1_slot::Slot::B].map(|s| zd1_slot::stamp(s).unwrap_or_default());
            *into.lock().unwrap() = s;
            std::thread::sleep(Duration::from_secs(5));
        }
    });
    stamps
}

/// The Wi-Fi as the supplicant last said, with the networks its last scan found (zd1-net's `wpa::Watch`, polled once
/// a second in a thread). A request to the supplicant waits up to 300 ms for its answer, longer while it is busy
/// joining a network, and the link must not wait: the SPI slave's 64-byte RX FIFO overruns within milliseconds of a
/// long MCU write (the likely cause of an Update BEGIN half received ~20 s after boot [HW 2026-11-02]).
pub struct Wifi {
    state: WifiState,
    ssid: String,
    keyed: bool,
    bssid: String,
    signal: u8,
    nets: Option<Vec<Network>>, // None: no supplicant
    scan: bool,                 // a read of the Scan record wants a new scan
}

pub fn watch_wifi() -> Arc<Mutex<Wifi>> {
    let shared = Arc::new(Mutex::new(Wifi {
        state: WifiState::Off,
        ssid: String::new(),
        keyed: false,
        bssid: String::new(),
        signal: 0,
        nets: None,
        scan: false,
    }));
    let wifi = shared.clone();
    std::thread::spawn(move || {
        let mut w = Watch::new("wlan0");
        loop {
            w.poll();
            let nets = w.networks();
            if std::mem::take(&mut wifi.lock().unwrap().scan) {
                w.scan();
            }
            let mut s = wifi.lock().unwrap();
            (s.state, s.keyed, s.signal, s.nets) = (w.state, w.keyed, w.signal, nets);
            s.ssid.clone_from(&w.ssid);
            s.bssid.clone_from(&w.bssid);
            drop(s);
            std::thread::sleep(Duration::from_secs(1));
        }
    });
    shared
}

/// The snapservers the last look over mDNS found (the `Servers` record), and whether one runs now (in a thread: a
/// look takes 1.5 s, and the link must not wait).
#[derive(Default)]
pub struct Servers {
    found: Vec<zd1_mdns::Found>,
    looking: bool,
}

pub const SNAPSERVER: &str = "_snapcast._tcp.local";

/// What the State record is made of, besides the settings.
pub struct Status<'a> {
    /// "zd1-os VERSION KIND"
    pub ident: &'a str,
    pub slot: Option<zd1_slot::Slot>,
    pub good: Option<zd1_slot::Slot>,
    pub boot: &'a str,
    pub mcu: &'a str,
    pub net: &'a Net,
    pub wifi: &'a Mutex<Wifi>,
    pub stamps: &'a Mutex<[String; 2]>,
    /// the module is the speaker's input
    pub input: bool,
    /// 0-100 %
    pub volume: u32,
    /// the receiver in front and its state (zd1-spi `player`)
    pub front: (u8, u8),
    /// a bit per receiver with a sender connected
    pub senders: u8,
}

/// The State record (the host link's `State` message, encoded with its codec; docs/module/settings.md): the
/// settings as stored (zd1-settings) and the status as this daemon knows it, the Wi-Fi's (its state, the access
/// point, the signal) from the supplicant (`Wifi`).
pub fn state(s: &Status) -> Vec<u8> {
    let slot = |s: Option<zd1_slot::Slot>| {
        Val::N(
            match s {
                Some(zd1_slot::Slot::A) => Slot::A,
                Some(zd1_slot::Slot::B) => Slot::B,
                None => Slot::None,
            }
            .value() as u32,
        )
    };
    let mut v = zd1_settings::record_values(&zd1_settings::load());
    let wifi = s.wifi.lock().unwrap();
    let stamps = s.stamps.lock().unwrap().clone();
    v.extend([("stamp_a", Val::from(cut(&stamps[0], 64))), ("stamp_b", Val::from(cut(&stamps[1], 64)))]);
    v.push(("boot", Val::from(cut(s.boot, 12))));
    let (st, fst) = s.front;
    v.extend([
        ("os", Val::from(s.ident)),
        ("slot", slot(s.slot)),
        ("good", slot(s.good)),
        ("mcu", Val::from(s.mcu)),
        ("eth_link", Val::B(s.net.eth_link)),
        ("eth_ip", Val::from(s.net.eth.as_str())),
        ("wifi_ip", Val::from(s.net.wifi.as_str())),
        ("wifi", Val::N(wifi.state.value() as u32)),
        ("bssid", Val::from(wifi.bssid.as_str())),
        ("signal", Val::N(wifi.signal as u32)),
        ("wifi_ssid", Val::from(wifi.ssid.as_str())),
        ("wifi_psk", Val::from(if wifi.keyed { "(set)" } else { "" })),
        ("input", Val::B(s.input)),
        ("volume", Val::N(s.volume)),
        ("front", Val::N(st as u32)),
        ("front_state", Val::N(fst as u32)),
        ("senders", Val::N(s.senders as u32)),
    ]);
    codec::encode("State", &v).unwrap_or_default()
}

/// The Scan record (docs/module/settings.md): the networks the supplicant's last scan found, one entry per SSID
/// (the strongest access point's), the strongest first, hidden ones left out, as many as fit a notification; and
/// a new scan started, for the next read. Without a supplicant (the radio off, no wlan0): `!` and why.
pub fn scan(wifi: &Mutex<Wifi>) -> Vec<u8> {
    let mut nets = {
        let mut w = wifi.lock().unwrap();
        w.scan = true;
        let Some(n) = w.nets.clone() else { return b"!no Wi-Fi: the radio is off".to_vec() };
        n
    };
    nets.sort_by_key(|n| -n.level);
    let mut seen: Vec<&[u8]> = Vec::new();
    let entries = nets
        .iter()
        .filter(|n| {
            !n.ssid.is_empty() && !seen.contains(&n.ssid.as_slice()) && {
                seen.push(&n.ssid);
                true
            }
        })
        .filter_map(|n| scan_entry(n).ok())
        .collect();
    codec::encode_list(&fit(entries))
}

/// The Networks record: the known Wi-Fi networks, the preferred first (their keys stay here).
pub fn networks() -> Vec<u8> {
    let e: Vec<Vec<u8>> = zd1_settings::networks()
        .iter()
        .filter_map(|n| {
            let sec = if n.psk.is_some() { WifiSecurity::Psk } else { WifiSecurity::Open };
            codec::encode(
                "KnownNetwork",
                &[("ssid", Val::from(n.ssid.as_str())), ("security", Val::N(sec.value() as u32))],
            )
            .ok()
        })
        .collect();
    codec::encode_list(&fit(e))
}

/// The Servers record: the snapservers the last look found; and a new look started in a thread (on each
/// interface with an address), for the next read.
pub fn servers(servers: &Arc<Mutex<Servers>>, net: &Net) -> Vec<u8> {
    let local: Vec<std::net::Ipv4Addr> = [&net.eth, &net.wifi].iter().filter_map(|a| a.parse().ok()).collect();
    let mut s = servers.lock().unwrap();
    let e: Vec<Vec<u8>> = s
        .found
        .iter()
        .filter_map(|f| {
            codec::encode(
                "Snapserver",
                &[
                    ("name", Val::from(cut(&f.name, 63))),
                    ("host", Val::from(f.addr.to_string().as_str())),
                    ("port", Val::N(f.port as u32)),
                ],
            )
            .ok()
        })
        .collect();
    if local.is_empty() {
        return b"!no network: no address on either interface".to_vec();
    }
    if !s.looking {
        s.looking = true;
        let shared = servers.clone();
        std::thread::spawn(move || {
            let found = zd1_mdns::browse_all(SNAPSERVER, &local, Duration::from_millis(1500));
            *shared.lock().unwrap() = Servers { found, looking: false };
        });
    }
    codec::encode_list(&fit(e))
}

/// The Pairings record: the controllers paired with AirPlay, the oldest first.
pub fn pairings() -> Vec<u8> {
    let e: Vec<Vec<u8>> = zd1_settings::pairings()
        .iter()
        .filter_map(|(id, admin)| {
            codec::encode("Pairing", &[("id", Val::from(cut(id, 63))), ("admin", Val::B(*admin))]).ok()
        })
        .collect();
    codec::encode_list(&fit(e))
}

#[cfg(test)]
mod tests {
    use super::Net;

    fn net(eth: &str, wifi: &str, eth_link: bool) -> Net {
        Net { eth: eth.into(), wifi: wifi.into(), eth_link }
    }

    #[test]
    fn the_address_is_the_network_the_speaker_is_on() {
        // no cable: eth0's fallback is no network
        assert_eq!(net("169.254.1.1", "192.0.2.40", false).ip(), "192.0.2.40");
        assert_eq!(net("169.254.1.1", "", false).ip(), "");
        // a cable with a lease wins
        assert_eq!(net("192.0.2.7", "192.0.2.40", true).ip(), "192.0.2.7");
        // a cable without a DHCP server: the Wi-Fi's if there is one, else the link-local one
        assert_eq!(net("169.254.1.1", "192.0.2.40", true).ip(), "192.0.2.40");
        assert_eq!(net("169.254.1.1", "", true).ip(), "169.254.1.1");
    }
}
