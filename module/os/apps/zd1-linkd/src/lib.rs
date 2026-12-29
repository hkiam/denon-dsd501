//! zd1-linkd: the MCU link once Linux runs on the module. It reaches the SPI slave, the GPIO and timer block and the
//! BL2 mailbox through /dev/mem (module/dm870) and serves the register protocol (module/link) to our MCU firmware in its
//! native dialect (zd1-spi spec::native; the only one our MCU speaks).
//! Until our MCU has greeted us (0xC3) only what a stock host knows is queued: the MCU bootloader's relay to BL2
//! reads nothing else. Our link starting (0x11 notified once) makes the MCU greet us, at boot or after a restart.
//!   to the MCU:  status ready (0x11), our identification (0x25 VersionImage: "zd1-os VERSION KIND", how our MCU tells
//!                our OS from the stock app), our dialect (0xD5), network (0x32 "21" = connected / "00"), IP (0x38),
//!                device name (0x58), our receivers (0xC6: the one in front and its state is the play state), picks
//!                (0xC0), volume requests (0xD4, a step), the State record (0xD6: the host link's `State` message,
//!                after the hello and whenever it changes, once a second at most; docs/module/settings.md). Our log is the kernel's, which goes to the console UART: the
//!                MCU logs that (init hands our stdout to /dev/kmsg)
//!   from the MCU: the speaker (0xD2: its volume, the cap, whether we are its input), key presses (0xD3), a receiver
//!                chosen on the speaker (0xC2), the configuration channel (0x45; our settings as "zd1/KEY": zd1-settings,
//!                our records as "zd1/@N"),
//!                shutdown (0xE2: acked before it cuts power), HCR 0x21 -> reboot into BL2, the debug services'
//!                mode (0xC1: only the MCU switches them, nothing on the network can), its version (0xC3), the good
//!                system slot (0xC4 b1, at ready: /run/zd1/good), an update (0xC5: zd1-update)
//! Apps talk to it over /run/zd1link (zd1-ctl): one text line per message, see `App::command` and `App::event`.
//! zd1-netd passes the network's host link requests the same way (`host SEQ HEX`, docs/protocol/net.md): the module's
//! own (settings, records) are answered here, the MCU's go through SPI reg 0xD9 (tunnel.rs).
//! The SPI slave's pads and clock are init's to set up (zd1-board): we only check them.
//! Polling: the SPI slave isn't bound to any kernel driver (no IRQ 20). It spins while a request or response is
//! mid-transfer and for 3 ms after the MCU's last byte (it keeps clocking idle bytes until our response is out: they
//! must not be left filling the RX FIFO, or the next request, e.g. a key press, is dropped), else sleeps one tick
//! (10 ms at HZ=100; the MCU waits up to 500 ms for a reply). Spinning whenever the MCU had talked recently (200 ms)
//! took 90 % of the CPU: this kernel's sched_yield() hardly yields.

use dm870::DevMem;
use dm870::pads::{self, pads};
use dm870::timers::timers;
use std::fs::OpenOptions;
use std::io::{ErrorKind, Read, Write};
use std::os::unix::net::{UnixListener, UnixStream};
use std::time::{Duration, Instant};
use zd1_link::Link;

const SOCKET: &str = "/run/zd1link";
/// The CnE path the MCU's bootloader reads (and sets to "autosense"): our OS has no CnE, both interfaces run.
const NETIF_MODE: &str = "Application/NetIF/mode";
use std::sync::{Arc, Mutex};
use zd1_hostlink::codec::{self, Val};
use zd1_hostlink::{Err, Record};
use zd1_link::reg;
use zd1_link::spi::codec::{config, net};
use zd1_link::spi::spec::{STOCK_F, STOCK_V, boot, native, player};
use zd1_sys::{hex, unhex};

mod mcufw;
pub mod records;
mod tunnel;

use records::{Net, Servers, Wifi, cstr, mtime, net_state, os_ident, setting_value, watch_stamps, watch_wifi};

struct Client {
    s: UnixStream,
    buf: Vec<u8>,
    id: u64,
    /// it asked for the State record whenever it changes (`subscribe state`: zd1-netd)
    state: bool,
}

/// The speaker as the MCU tells it (0xD2).
#[derive(Clone, Copy, PartialEq)]
struct Speaker {
    step: u8,
    cap: u8,
    input: bool,
}

struct App {
    link: Link<DevMem>,
    setting_err: Option<(String, String)>, // a refused setting: its key and why, for the MCU's read-back
    name: String,                          // the device name we told the MCU (zd1-settings `name`)
    clients: Vec<Client>,
    net: Net,
    volume: Option<u32>,      // the module's volume as apps see it: % of the speaker's 0..cap
    speaker: Option<Speaker>, // the MCU's last 0xD2
    audio_on: bool,
    owner: Option<String>,    // the source playing now (`state playing SOURCE`)
    front: (u8, u8),          // the receiver in front and its state (0xC6 [0], [1])
    sessions: Vec<(u64, u8)>, // receivers with a sender connected: (client id, receiver)
    shown: [u8; 3],           // what the MCU was told on 0xC6
    next_id: u64,
    intents: u8,                             // counts the picks (0xC0 b1)
    greeted: bool,                           // our MCU firmware greeted us (0xC3): out of the stock-safe mode
    try_after_hello: Option<zd1_slot::Slot>, // a `try` asked for before the MCU's hello: sent with it
    ident: String,                           // "zd1-os VERSION KIND"
    slot: Option<zd1_slot::Slot>,            // the slot we run from (none: the rescue, an initramfs)
    boot: String,                            // the boot image's identity (zd1.boot=; empty: an older one)
    good: Option<zd1_slot::Slot>,            // the good slot, as the MCU said at ready (0xC4 b1)
    mcu: String,                             // the MCU firmware's version (0xC3)
    state_shown: Vec<u8>,                    // the State record as the MCU last got it (0xD6)
    wifi: Arc<Mutex<Wifi>>,                  // the supplicant's word: the Wi-Fi's state, access point, signal
    servers: Arc<Mutex<Servers>>,            // the snapservers found over mDNS, and whether a look runs
    stamps: Arc<Mutex<[String; 2]>>,         // what slots A and B hold (zd1-slot's stamps; read in a thread)
    update: Option<std::process::Child>,     // zd1-update while it runs
    hbl_peer: bool,                          // the host used the configuration channel as the MCU's bootloader does
    asked_at: Option<Instant>,               // we asked the MCU for its bootloader (mcufw::ASKED), when
    mcufw: Option<mcufw::Serve>,             // the MCU's own firmware going to its bootloader (we play BL2)
    tunnel: tunnel::Tunnel,                  // the network's requests for the MCU (SPI reg 0xD9)
    pieces: Vec<(u64, u8, Vec<u8>)>,         // a record a network client reads in pieces: (client, record, its bytes)
    state_sent: Vec<u8>,                     // the State record as the subscribers last got it
}

impl App {
    /// A line for the log: stdout, which init hands to the kernel log (and so the console the MCU logs).
    fn say(&mut self, s: &str) {
        print!("{s}");
        let _ = std::io::stdout().flush();
    }

    /// To every connected app; a client that can't take it is dropped.
    fn event(&mut self, line: &str) {
        self.event_except(0, line);
    }

    /// To every connected app but `id` (0: none left out).
    fn event_except(&mut self, id: u64, line: &str) {
        let msg = format!("{line}\n");
        self.clients.retain_mut(|c| c.id == id || c.s.write_all(msg.as_bytes()).is_ok());
    }

    /// The speaker from the MCU (0xD2): our input or not (`audio on|off`), and its volume as apps see it (`volume N`,
    /// unless it is what they asked for).
    fn speaker(&mut self, p: &[u8]) {
        if p.len() < 4 || p[0] < native::PROTO {
            return;
        }
        let sp = Speaker { step: p[1], cap: p[2], input: p[3] & native::INPUT != 0 };
        let was = self.speaker.replace(sp);
        if was.map(|w| w.input) != Some(sp.input) {
            self.audio_on = sp.input;
            self.event(if sp.input { "audio on" } else { "audio off" });
        }
        let asked = self.volume.is_some_and(|v| native::step_from_percent(v as u8, sp.cap) == sp.step);
        if !asked {
            let v = native::percent_from_step(sp.step, sp.cap) as u32;
            self.volume = Some(v);
            self.event(&format!("volume {v}"));
        }
    }

    /// An app's volume (0-100 % of the speaker's 0..cap) to the MCU (0xD4) and the other apps.
    fn set_volume(&mut self, id: u64, p: u32) {
        let p = p.min(100);
        let Some(sp) = self.speaker else { return self.say("[zd1-linkd] volume before the MCU's hello: dropped\n") };
        self.volume = Some(p);
        self.notify(reg::VOLUME_SET, &[native::step_from_percent(p as u8, sp.cap), 0]);
        self.event_except(id, &format!("volume {p}"));
    }

    /// The stock-safe mode: until our MCU firmware has greeted us (0xC3), only registers the stock tables know are
    /// queued; ours (0xC0, 0xC6, 0xD4) only update their values. A stock host skips a register it doesn't know (the
    /// MCU bootloader's relay, our way back to BL2, reads 0x0C again and again, it never sends HCR 0x21,
    /// docs/mcu/bootloader-dfu.md), and the queue stays stuck on it. That host never greets.
    fn notify(&mut self, reg: u8, data: &[u8]) {
        if !self.greeted && !STOCK_F.contains(&reg) && !STOCK_V.contains(&reg) {
            self.link.set_value(reg, data);
            return;
        }
        if !self.link.notify(reg, data) {
            self.say(&format!("[zd1-linkd] notification 0x{reg:02x} dropped (queue full)\n"));
        }
    }

    /// The State record as this daemon knows it ([`records::state`]).
    fn state_record(&self) -> Vec<u8> {
        records::state(&records::Status {
            ident: &self.ident,
            slot: self.slot,
            good: self.good,
            boot: &self.boot,
            mcu: &self.mcu,
            net: &self.net,
            wifi: &self.wifi,
            stamps: &self.stamps,
            input: self.audio_on,
            volume: self.volume.unwrap_or(0),
            front: self.front,
            senders: self.sessions.iter().fold(0u8, |m, &(_, p)| m | 1 << p),
        })
    }

    /// The State record to the MCU when it changed: once a second (the rate limit), at the hello, and after a write
    /// from the host.
    fn push_state(&mut self) {
        let r = self.state_record();
        if self.greeted && r != self.state_shown {
            self.notify(reg::STATE, &r);
            self.state_shown = r.clone();
        }
        if r != self.state_sent && self.clients.iter().any(|c| c.state) {
            self.state_out(&r);
            self.state_sent = r;
        }
    }

    /// The State record to the clients that asked for it (`subscribe state`), as `state HEX`.
    fn state_out(&mut self, r: &[u8]) {
        let line = format!("state {}\n", hex(r));
        self.clients.retain_mut(|c| !c.state || c.s.write_all(line.as_bytes()).is_ok());
    }

    /// The device name (0x58) from the settings, when it changed.
    fn publish_name(&mut self) {
        let n = zd1_settings::get("name").unwrap_or_default();
        if n != self.name {
            self.notify(reg::DEVICE_NAME, n.as_bytes());
            self.name = n;
        }
    }

    /// The MCU starts an update (reg 0xC5: size, baud, sha256, the stamp): zd1-update takes the console UART. One at
    /// a time: a second would read the same line.
    fn update(&mut self, p: &[u8]) {
        if self.update.is_some() {
            self.say("[zd1-linkd] update: one runs already: refused\n");
            return;
        }
        if p.len() < 41 {
            self.say("[zd1-linkd] update: a short request\n");
            return;
        }
        let size = u32::from_le_bytes(p[0..4].try_into().unwrap());
        let baud = match u32::from_le_bytes(p[4..8].try_into().unwrap()) {
            0 => 1_000_000,
            b => b,
        };
        let sha = hex(&p[8..40]);
        let id = String::from_utf8_lossy(&p[40..]).trim_end_matches('\0').to_string();
        self.say(&format!("[zd1-linkd] update: {size} bytes at {baud} baud, stamp \"{id}\"\n"));
        let log = OpenOptions::new().create(true).write(true).truncate(true).open("/var/log/zd1-update.log");
        let child = std::process::Command::new("zd1-update")
            .args([size.to_string(), baud.to_string(), sha, id])
            .stdin(std::process::Stdio::null())
            .stdout(log.as_ref().ok().and_then(|f| f.try_clone().ok()).map_or(std::process::Stdio::null(), Into::into))
            .stderr(log.ok().map_or(std::process::Stdio::null(), Into::into))
            .spawn();
        match child {
            Ok(c) => self.update = Some(c),
            Err(e) => self.say(&format!("[zd1-linkd] update: zd1-update: {e}\n")),
        }
    }

    /// Once zd1-update has ended: the console back if it couldn't give it back itself (killed, or a panic).
    fn reap_update(&mut self) {
        let Some(c) = &mut self.update else { return };
        if !matches!(c.try_wait(), Ok(Some(_)) | Err(_)) {
            return;
        }
        self.update = None;
        zd1_update::restore();
    }

    /// The debug services' mode from the MCU (0xC1 b0: 0 the image's default, 1 on, 2 off), handed to init, which
    /// decides with the image's default.
    fn debug_mode(&mut self, mode: u8) {
        let what = match mode {
            1 => "on",
            2 => "off",
            _ => "default",
        };
        if let Err(e) = zd1_svc::request(&format!("debug {what}")) {
            self.say(&format!("[zd1-linkd] debug {what}: {e}\n"));
        }
    }

    /// The receiver in front, its state and the receivers with a sender, to the MCU (0xC6), when any changed.
    fn publish_player(&mut self) {
        self.sessions.retain(|&(id, _)| self.clients.iter().any(|c| c.id == id)); // its app went away
        let on = self.sessions.iter().fold(0u8, |m, &(_, p)| m | 1 << p);
        if self.front.1 != player::PLAYING && self.front.0 != player::NONE && on & 1 << self.front.0 == 0 {
            self.front = (player::NONE, player::STOPPED); // paused in front, its sender (or its app) gone
        }
        let p = [self.front.0, self.front.1, on];
        if p != self.shown {
            self.shown = p;
            self.notify(reg::PLAYER, &p);
        }
    }
    fn set_front(&mut self, p: (u8, u8)) {
        self.front = p;
        self.publish_player();
    }

    /// A key from the speaker, for the receiver in front (else the only one with a sender): `key KEY SOURCE`. A key
    /// to everyone would reach every connected sender (next on Spotify skipping a paused AirPlay sender too).
    fn key(&mut self, key: &str) {
        let to = if self.front.0 != player::NONE {
            Some(self.front.0)
        } else if self.sessions.len() == 1 {
            Some(self.sessions[0].1)
        } else {
            None
        };
        match to.and_then(player::source_name) {
            Some(name) => self.event(&format!("key {key} {name}")),
            None => self.say(&format!("[zd1-linkd] key {key}: no receiver in front\n")),
        }
    }

    /// A receiver picked on a phone or in an app (`intent SOURCE`): in front, the others pause, and the MCU is told
    /// (0xC0) so it switches to the module at once and says so.
    fn intent(&mut self, src: &str) {
        let who = player::from_source(src);
        self.say(&format!("[zd1-linkd] {src} picked\n"));
        if self.owner.as_deref().is_some_and(|o| o != src) {
            self.owner = None;
        }
        self.event(&format!("yield {src}"));
        if self.front != (who, player::PLAYING) {
            self.set_front((who, player::PAUSED));
        }
        self.intents = self.intents.wrapping_add(1);
        self.notify(reg::INTENT, &[who, self.intents]);
    }

    /// A receiver chosen on the speaker (0xC2): the others pause their senders, that one resumes.
    fn select(&mut self, who: u8) {
        let Some(name) = player::source_name(who) else { return };
        self.say(&format!("[zd1-linkd] {name} chosen on the speaker\n"));
        if self.owner.as_deref().is_some_and(|o| o != name) {
            self.owner = None;
        } // being paused
        self.event(&format!("yield {name}"));
        self.event(&format!("select {name}"));
        if self.front != (who, player::PLAYING) {
            self.set_front((who, player::PAUSED));
        }
    }

    fn publish_net(&mut self, n: Net) {
        let up = !n.ip().is_empty();
        self.notify(reg::NET_STATUS, if up { &net::CONNECTED } else { &net::DOWN });
        if up {
            self.notify(reg::IP, &cstr(n.ip()));
            self.event(&format!("net up {}", n.ip()));
        } else {
            self.event("net down");
        }
        self.net = n;
    }

    /// A line from an app (client `id`).
    fn command(&mut self, id: u64, line: &str) {
        let (cmd, arg) = line.split_once(' ').unwrap_or((line, ""));
        match cmd {
            "intent" => self.intent(arg.trim()),
            "session" => {
                // `session on|off SOURCE`: a sender connected / gone
                let (on, src) = arg.split_once(' ').unwrap_or((arg, "app"));
                let who = player::from_source(src.trim());
                self.sessions.retain(|&(i, p)| !(i == id && p == who));
                if on == "on" {
                    self.sessions.push((id, who));
                }
                self.publish_player();
            }
            "state" => {
                // one speaker, several sources: the newest `playing` owns it; the others are told to let go of the
                // audio device (`yield`) and get it back when the owner stops (`resume`). An app that names no
                // source is "app". Only the owner's stop / pause reaches the MCU while one plays.
                // The receiver in front (0xC6): the owner while one plays, else the last one paused or chosen until
                // it stops; only its pause / stop reaches the MCU (one waiting to resume after a choice on the
                // speaker isn't overruled by the one it replaced stopping).
                let (st, src) = arg.split_once(' ').unwrap_or((arg, "app"));
                let src = src.trim();
                let who = player::from_source(src);
                match st {
                    "playing" => {
                        if self.owner.as_deref() != Some(src) {
                            self.event(&format!("yield {src}"));
                            self.owner = Some(src.to_string());
                        }
                        self.set_front((who, player::PLAYING));
                    }
                    "paused" | "stopped" => {
                        // stopped with its sender still connected (an AirPlay stream torn down on pause, the session
                        // kept): paused, as a person sees it
                        let st =
                            if st == "stopped" && self.sessions.iter().any(|&(_, p)| p == who) { "paused" } else { st };
                        match self.owner.as_deref() {
                            Some(o) if o != src => return, // not the one playing: keep the speaker's state
                            Some(_) => {
                                self.owner = None;
                                self.event(&format!("resume {src}"));
                            }
                            None => {}
                        }
                        if self.front.0 != player::NONE && self.front.0 != who {
                            return;
                        }
                        self.set_front(if st == "paused" {
                            (who, player::PAUSED)
                        } else {
                            (player::NONE, player::STOPPED)
                        });
                    }
                    _ => self.say(&format!("[zd1-linkd] unknown command: {line}\n")),
                }
            }
            "volume" => {
                if let Ok(p) = arg.parse::<u32>() {
                    self.set_volume(id, p)
                }
            }
            "log" => {
                let s = format!("{arg}\n");
                self.say(&s);
            }
            "track" => {} // title and artist: the Zeppelin has no display
            "mcu-update" => self.mcu_update(),
            "host" => self.host_request(id, arg),
            "try" => self.try_slot(arg.trim()),
            "subscribe" if arg.trim() == "state" => {
                let r = self.state_record();
                if let Some(c) = self.clients.iter_mut().find(|c| c.id == id) {
                    c.state = true;
                    let _ = c.s.write_all(format!("state {}\n", hex(&r)).as_bytes());
                }
            }
            _ => self.say(&format!("[zd1-linkd] unknown command: {line}\n")),
        }
    }

    /// A write from the MCU.
    fn mcu(&mut self, e: zd1_link::Event) {
        match (e.reg, e.v) {
            (reg::SPEAKER, true) => self.speaker(e.payload()),
            (reg::KEY, false) => match native::key_name((e.value >> 8) as u8) {
                Some(k) => self.key(k),
                None => self.say(&format!("[zd1-linkd] key 0x{:04x}?\n", e.value)),
            },
            (reg::CONFIG, true) => self.config_request(e.payload()),
            (reg::SELECT, false) => self.select((e.value >> 8) as u8),
            (reg::DEBUG, false) => self.debug_mode((e.value >> 8) as u8),
            (reg::UPDATE, true) => self.update(e.payload()),
            (reg::HOST, true) => {
                if let Some((client, seq, reply)) = self.tunnel.reply(e.payload()) {
                    self.host_reply(client, seq, &reply);
                }
            }
            (reg::XM_HOST, true) if self.mcufw.is_some() => {
                if let Some(&c) = e.payload().first() {
                    let out = self.mcufw.as_mut().unwrap().control(c, Instant::now());
                    self.mcufw_out(out);
                }
            }
            (reg::BOOT, false) => {
                // at ready: the good slot now (zd1-slot)
                let good = match e.value as u8 {
                    boot::SLOT_A => zd1_slot::Slot::A,
                    boot::SLOT_B => zd1_slot::Slot::B,
                    _ => return,
                };
                let _ = std::fs::create_dir_all("/run/zd1");
                let _ = std::fs::write("/run/zd1/good", format!("{}\n", good.name()));
                self.good = Some(good);
                self.mcu_follow();
            }
            (reg::MCU_VERSION, true) => {
                let v = String::from_utf8_lossy(e.payload()).trim_end_matches('\0').to_string();
                let _ = std::fs::create_dir_all("/run/zd1");
                let _ = std::fs::write("/run/zd1/mcu-version", format!("{v}\n"));
                self.say(&format!("[zd1-linkd] MCU firmware {v}\n"));
                // our MCU firmware runs: no ask of ours is out (a bootloader calling later is on its own)
                if std::fs::remove_file(mcufw::ASKED).is_ok() {
                    self.say("[zd1-linkd] our MCU firmware is back: the ask for its bootloader is over\n");
                }
                self.asked_at = None;
                // every hello gets our state (the speaker's comes after it, 0xD2), not only the first
                self.greeted = true;
                self.mcu = v;
                if let Some(slot) = self.try_after_hello.take() {
                    self.try_slot(slot.name());
                }
                let p = self.shown;
                self.notify(reg::PLAYER, &p);
                self.state_shown.clear();
                self.push_state();
            }
            (reg::SHUTDOWN, _) => {
                // the MCU is about to cut our power
                self.say("[zd1-linkd] shutdown requested by the MCU\n");
                let _ = std::process::Command::new("sync").status();
                self.notify(reg::SHUTDOWN, &[0x01, 0x00]);
            }
            _ => {}
        }
    }

    /// The configuration channel (0x45, zd1-spi codec::config): reads reply by notification on 0x45. Names
    /// "zd1/KEY" are our settings (zd1-settings; docs/module/settings.md): a write stores and applies it, a read
    /// answers the value in effect (secrets as "(set)"), or "!why" once after a write was refused; "zd1/?" the keys.
    fn config_request(&mut self, p: &[u8]) {
        let Some(req) = config::parse(p) else { return };
        let name = String::from_utf8_lossy(req.name).into_owned();
        let value = String::from_utf8_lossy(req.value).into_owned();
        if let Some(n) = name.strip_prefix("zd1/@") {
            // a record by number (docs/module/settings.md)
            if !req.op.is_read() {
                return;
            }
            let r = match n.parse::<u8>() {
                Ok(n) => self.record(n),
                Err(_) => format!("!no record {n}").into_bytes(),
            };
            self.notify(reg::CONFIG, &r);
            return;
        }
        if let Some(key) = name.strip_prefix("zd1/") {
            if req.op.is_read() {
                let refused = self.setting_err.as_ref().is_some_and(|(k, _)| k == key);
                let v = if refused { format!("!{}", self.setting_err.take().unwrap().1) } else { setting_value(key) };
                self.notify(reg::CONFIG, v.as_bytes());
            } else if let Err(e) = self.write_setting(key, &value) {
                self.setting_err = Some((key.to_string(), e));
            }
            return;
        }
        // the MCU's bootloader (the ZD1L's HBL, our ZD1 preloader) before it asks for BL2: it sets the HWID in the
        // persistent parameters and makes sure the CnE's NetIF mode is "autosense" (docs/mcu/bootloader-hbl.md)
        if !self.greeted && (name == "HWID" || name == NETIF_MODE) {
            self.hbl_peer = true;
            self.say(&format!("[zd1-linkd] config {name} from the MCU's bootloader\n"));
            if req.op.is_read() {
                self.notify(reg::CONFIG, b"autosense");
            }
            return;
        }
        // not ours (the stock MCU firmware's Cne paths): its value never in the log, a read gets "!"
        self.say(&format!("[zd1-linkd] config {name}: not a zd1/ setting\n"));
        if req.op.is_read() {
            self.notify(reg::CONFIG, format!("!not a zd1/ setting: {name}").as_bytes());
        }
    }

    /// A record by its number (docs/module/settings.md), or `!` and why.
    fn record(&mut self, n: u8) -> Vec<u8> {
        match Record::from(n) {
            Record::State => self.state_record(),
            Record::Scan => records::scan(&self.wifi),
            Record::Networks => records::networks(),
            Record::Servers => records::servers(&self.servers, &self.net),
            Record::Pairings => records::pairings(),
            Record::Controllers => records::controllers(),
            _ => format!("!no record {n}").into_bytes(),
        }
    }

    /// Write a setting or do an action (from the MCU's configuration channel or the network), applied at once.
    fn write_setting(&mut self, key: &str, value: &str) -> Result<(), String> {
        let action = zd1_settings::action(key).is_some();
        let r = if action { zd1_settings::act(key, value) } else { zd1_settings::set(key, value) };
        if let Err(e) = r {
            self.say(&format!("[zd1-linkd] setting refused: {e}\n"));
            return Err(e);
        }
        self.say(&format!(
            "[zd1-linkd] {} {key} = {}\n",
            if action { "action" } else { "setting" },
            zd1_settings::shown(key, value)
        ));
        zd1_settings::apply(key);
        if key == "name" || key == "reset" {
            self.publish_name();
        }
        // the record now, not within the second: queued before the read-back's answer, so a host that reads it after
        // its write sees the write
        self.push_state();
        Ok(())
    }

    /// A request from the network (zd1-netd: a paired client's, `host SEQ HEX`; docs/protocol/net.md). The module's
    /// own are answered here as the MCU answers them over USB; the MCU's go through the tunnel.
    fn host_request(&mut self, id: u64, arg: &str) {
        let Some((seq, msg)) = arg.split_once(' ').and_then(|(s, h)| Some((s.parse::<u16>().ok()?, unhex(h)?))) else {
            return self.say("[zd1-linkd] host: SEQ HEX\n");
        };
        let m = match codec::decode(&msg) {
            Ok(m) => m,
            Err(e) => return self.host_reply(id, seq, &codec::error_reply(Err::Malformed, &e.to_string())),
        };
        let reply = match m.name() {
            "ModRecord" => {
                let (rec, off) = (m.n("record") as u8, m.n("offset") as usize);
                let cached = self.pieces.iter().position(|p| p.0 == id && p.1 == rec);
                let bytes = match cached {
                    Some(i) if off > 0 => self.pieces[i].2.clone(),
                    _ => {
                        let b = self.record(rec);
                        self.pieces.retain(|p| p.0 != id);
                        self.pieces.push((id, rec, b.clone()));
                        b
                    }
                };
                let piece = &bytes[off.min(bytes.len())..(off + 240).min(bytes.len())];
                codec::encode("RecordReply", &[("total", Val::N(bytes.len() as u32)), ("data", Val::from(piece))])
            }
            "GetSetting" => codec::encode("SettingReply", &[("value", Val::from(setting_value(&m.s("key"))))]),
            "SetSetting" => {
                let key = m.s("key");
                let v = match self.write_setting(&key, &m.s("value")) {
                    Ok(()) => setting_value(&key),
                    Err(e) => format!("!{e}"),
                };
                codec::encode("SettingReply", &[("value", Val::from(v))])
            }
            _ if !self.greeted => Ok(codec::error_reply(Err::Module, "our MCU firmware hasn't greeted the module")),
            name => {
                let wait = zd1_hostlink::message(name).map_or(2000, |d| d.timeout(&m.vals)) + 3000;
                self.tunnel.push(id, seq, msg, Duration::from_millis(wait as u64));
                return;
            }
        };
        let reply = reply.unwrap_or_else(|e| codec::error_reply(Err::Arg, &e.to_string()));
        self.host_reply(id, seq, &reply);
    }

    /// A reply to the network's client `id` (0: gone).
    fn host_reply(&mut self, id: u64, seq: u16, reply: &[u8]) {
        let line = format!("host {seq} {}\n", hex(reply));
        if let Some(c) = self.clients.iter_mut().find(|c| c.id == id) {
            let _ = c.s.write_all(line.as_bytes());
        }
    }

    /// The tunnel's next request to the MCU, and one it never answered.
    fn pump_tunnel(&mut self) {
        let now = Instant::now();
        if let Some((id, seq)) = self.tunnel.expired(now) {
            self.say("[zd1-linkd] the MCU didn't answer a request from the network\n");
            self.host_reply(id, seq, &codec::error_reply(Err::Module, "the MCU didn't answer"));
        }
        if self.greeted
            && let Some(p) = self.tunnel.next(now)
        {
            self.notify(reg::HOST, &p);
        }
    }

    /// Start a slot once (reg 0xD8): our OS installed a system there itself (zd1-netd's update, the rescue's
    /// self-install). Asked before our MCU firmware's hello (the rescue's copy may end first), it goes with the hello.
    fn try_slot(&mut self, s: &str) {
        let Some(slot) = zd1_slot::Slot::parse(s) else { return self.say("[zd1-linkd] try a|b\n") };
        if !self.greeted {
            self.try_after_hello = Some(slot);
            return self.say(&format!("[zd1-linkd] slot {} to start once after the MCU's hello\n", slot.name()));
        }
        self.say(&format!("[zd1-linkd] asking the MCU to start slot {} once\n", slot.name()));
        unsafe { libc::sync() };
        self.notify(reg::TRY, &[if slot == zd1_slot::Slot::A { boot::SLOT_A } else { boot::SLOT_B }, 0]);
    }

    /// At the MCU's hello (its version, then the good slot): the MCU's app this system carries, if the MCU runs
    /// another (docs/protocol/net.md, The MCU follows its OS), staged and asked for.
    fn mcu_follow(&mut self) {
        let Ok(app) = std::fs::read(mcufw::CARRIED) else { return }; // an image without one (the emulator's dev boot)
        let Some(carried) = zd1_release::ident::find(&app).map(|i| i.version) else {
            return self.say(&format!("[zd1-linkd] {}: no version in it\n", mcufw::CARRIED));
        };
        let asked = std::fs::read_to_string(mcufw::FOLLOWED).unwrap_or_default();
        let asked = asked.split_once(' ').and_then(|(v, n)| Some((v, n.trim().parse().ok()?)));
        let confirmed = self.slot.is_some() && self.slot == self.good;
        match mcufw::follow(&self.mcu, &carried, asked, confirmed) {
            mcufw::Follow::Same => {
                let _ = std::fs::remove_file(mcufw::FOLLOWED);
                // taken: nothing left staged, so B&W's bootloader calling later (the key-hold, Bl2Updater) gets BL2
                // also from a rescue older than mcufw::ASKED, which serves whatever is staged
                if std::fs::remove_file(mcufw::PENDING).is_ok() {
                    self.say("[zd1-linkd] the MCU runs this system's app: the staged copy is gone\n");
                    unsafe { libc::sync() };
                }
            }
            mcufw::Follow::Not(why) => {
                self.say(&format!("[zd1-linkd] MCU {}, this system's {carried}: left alone ({why})\n", self.mcu))
            }
            mcufw::Follow::GaveUp => self.say(&format!(
                "[zd1-linkd] MCU {}: sent {carried} {} times, it doesn't run it: not again\n",
                self.mcu,
                mcufw::TRIES
            )),
            mcufw::Follow::Ask(n) => {
                // the MCU takes it once a person confirms at the speaker (mcu/src/mcufw.c): asked at every hello until
                // then; a try counts when its bootloader takes the transfer (mcu_firmware_to_serve)
                self.say(&format!(
                    "[zd1-linkd] MCU {}: this system carries {carried}: asking for it (transfer {n})\n",
                    self.mcu
                ));
                let staged =
                    std::fs::create_dir_all("/data/zd1/mcu").and_then(|_| std::fs::write(mcufw::PENDING, &app));
                match staged {
                    Ok(()) => self.mcu_update(),
                    Err(e) => self.say(&format!("[zd1-linkd] {}: {e}\n", mcufw::PENDING)),
                }
            }
        }
    }

    /// Ask our MCU firmware for the app staged in mcufw::PENDING (reg 0xD7): it goes into what takes it (the ZD1's
    /// preloader, the ZD1L's bootloader), which powers us again and asks for BL2; we serve it then.
    fn mcu_update(&mut self) {
        let staged = std::fs::read(mcufw::PENDING).map_err(|e| e.to_string()).and_then(|f| mcufw::check_dmb(&f));
        match staged {
            Err(e) => self.say(&format!("[zd1-linkd] mcu-update: {}: {e}\n", mcufw::PENDING)),
            Ok(()) if !self.greeted => self.say("[zd1-linkd] mcu-update: no MCU firmware of ours to ask\n"),
            Ok(()) => {
                // the MCU cuts our power on its way to its bootloader: what is staged, and that we asked, must be on
                // the NAND first (an image written just before lost its tail [EMU 2026-11-19])
                if let Err(e) = std::fs::write(mcufw::ASKED, b"") {
                    return self.say(&format!("[zd1-linkd] mcu-update: {}: {e}\n", mcufw::ASKED));
                }
                self.asked_at = Some(Instant::now());
                unsafe {
                    libc::sync();
                }
                self.say("[zd1-linkd] mcu-update: asking the MCU for its bootloader\n");
                self.notify(reg::MCU_FW, &[1, 0]);
            }
        }
    }

    /// The app to serve the MCU's bootloader when it asks for BL2: only to a host that isn't our MCU firmware (it
    /// never greeted) and spoke as the bootloader does, with a good `.dmb` staged. Else the HCR means BL2 itself.
    fn mcu_firmware_to_serve(&mut self) -> Option<Vec<u8>> {
        if self.greeted || !self.hbl_peer {
            return None;
        }
        if !std::path::Path::new(mcufw::ASKED).exists() {
            self.say("[zd1-linkd] the MCU's bootloader calls on its own (we asked for nothing): BL2 itself\n");
            return None;
        }
        let image = std::fs::read(mcufw::PENDING).ok()?;
        match mcufw::check_dmb(&image) {
            Ok(()) => {
                // a try of this version (FOLLOWED: a version the MCU never takes is sent mcufw::TRIES times)
                if let Some(v) = zd1_release::ident::find(&image).map(|i| i.version) {
                    let before = std::fs::read_to_string(mcufw::FOLLOWED).unwrap_or_default();
                    let n = match before.split_once(' ') {
                        Some((w, n)) if w == v => n.trim().parse::<u32>().unwrap_or(0) + 1,
                        _ => 1,
                    };
                    let _ = std::fs::write(mcufw::FOLLOWED, format!("{v} {n}\n"));
                }
                Some(image)
            }
            Err(e) => {
                self.say(&format!("[zd1-linkd] {}: {e}: not served\n", mcufw::PENDING));
                None
            }
        }
    }

    fn mcufw_out(&mut self, out: Vec<mcufw::Out>) {
        for o in out {
            match o {
                mcufw::Out::Status(v) => self.link.set_status(v),
                mcufw::Out::Notify(r, d) => self.notify(r, &d),
                mcufw::Out::Say(s) => self.say(&s),
                mcufw::Out::Done(ok) => {
                    self.mcufw = None;
                    self.hbl_peer = false;
                    if ok {
                        // the image stays staged until the MCU reports the version it carries
                        let _ = std::fs::write("/data/zd1/mcu/sent", b"");
                    } else {
                        self.link.set_status(zd1_link::spi::spec::status::READY);
                    }
                }
            }
        }
    }

    fn accept(&mut self, l: &UnixListener) {
        while let Ok((s, _)) = l.accept() {
            let _ = s.set_nonblocking(true);
            self.next_id += 1;
            let mut c = Client { s, buf: Vec::new(), id: self.next_id, state: false };
            let mut hello = format!("audio {}\n", if self.audio_on { "on" } else { "off" });
            if let Some(v) = self.volume {
                hello += &format!("volume {v}\n");
            }
            hello +=
                &if self.net.ip().is_empty() { "net down\n".into() } else { format!("net up {}\n", self.net.ip()) };
            let _ = c.s.write_all(hello.as_bytes()); // a one-shot `zd1-ctl CMD` may be gone already: read it anyway
            self.clients.push(c);
        }
    }

    fn read_clients(&mut self) {
        let mut lines = Vec::new();
        let mut buf = [0u8; 512];
        let mut gone = Vec::new();
        self.clients.retain_mut(|c| {
            let keep = loop {
                match c.s.read(&mut buf) {
                    Ok(0) => break false,
                    Ok(n) => {
                        c.buf.extend_from_slice(&buf[..n]);
                        while let Some(i) = c.buf.iter().position(|&b| b == b'\n') {
                            let l: Vec<u8> = c.buf.drain(..=i).collect();
                            lines.push((c.id, String::from_utf8_lossy(&l).trim().to_string()));
                        }
                    }
                    Err(e) if e.kind() == ErrorKind::WouldBlock => break true,
                    Err(e) if e.kind() == ErrorKind::Interrupted => continue,
                    Err(_) => break false,
                }
            };
            if !keep {
                gone.push(c.id);
            }
            keep
        });
        for (id, l) in lines {
            if !l.is_empty() {
                self.command(id, &l);
            }
        }
        if !gone.is_empty() {
            // an app went: its sessions with it, its requests from the network
            self.pieces.retain(|p| !gone.contains(&p.0));
            for id in gone {
                self.tunnel.forget(id);
            }
            self.publish_player();
        }
    }
}

pub fn main() {
    let mut mem = match DevMem::open() {
        Ok(m) => m,
        Err(e) => {
            eprintln!("zd1-linkd: /dev/mem: {e}");
            std::process::exit(1);
        }
    };
    let _ = std::fs::create_dir_all("/run");
    let _ = std::fs::remove_file(SOCKET);
    let listener = UnixListener::bind(SOCKET).and_then(|l| {
        l.set_nonblocking(true)?;
        Ok(l)
    });
    if let Err(e) = &listener {
        eprintln!("zd1-linkd: {SOCKET}: {e}");
    }
    if !pads(&mut mem).holds(&pads::BL2) {
        eprintln!("zd1-linkd: the pads aren't routed (init's zd1-board up didn't run): the MCU won't hear us");
    }
    let mut app = App {
        link: Link::new(mem),
        setting_err: None,
        name: String::new(),
        clients: Vec::new(),
        net: Net::default(),
        volume: None,
        speaker: None,
        audio_on: false,
        owner: None,
        front: (player::NONE, player::STOPPED),
        sessions: Vec::new(),
        shown: [0; 3],
        next_id: 0,
        intents: 0,
        greeted: false,
        try_after_hello: None,
        ident: os_ident(),
        slot: zd1_slot::boot().running,
        boot: zd1_slot::boot().image,
        good: None,
        mcu: String::new(),
        state_shown: Vec::new(),
        wifi: watch_wifi(),
        servers: Arc::default(),
        stamps: watch_stamps(),
        update: None,
        hbl_peer: false,
        asked_at: None,
        mcufw: None,
        tunnel: tunnel::Tunnel::default(),
        pieces: Vec::new(),
        state_sent: Vec::new(),
    };
    app.say("[zd1-linkd] MCU link up (SPI slave via /dev/mem)\n");
    let ident = app.ident.clone();
    app.link.set_value(reg::VERSION_IMAGE, &cstr(&ident));
    app.link.set_reg(reg::LINK_PROTO, native::PROTO as u16);
    app.say(&format!("[zd1-linkd] {ident}\n"));
    app.publish_name();
    let mut settings_mtime = mtime(zd1_settings::FILE);
    app.notify(reg::PLAYER, &[player::NONE, player::STOPPED, 0]);
    let n = net_state();
    app.publish_net(n);
    let mut last_activity = timers(app.link.mmio()).now();
    let mut last_net = Instant::now();
    #[cfg(feature = "debug")]
    let mut trace = std::env::var_os("ZD1LINKD_TRACE").map(|_| 0usize); // every MCU request on the console
    loop {
        let before = app.link.activity();
        app.link.poll();
        if app.link.bl2_requested() && app.mcufw.is_none() {
            match app.mcu_firmware_to_serve() {
                Some(image) => {
                    app.link.set_reg(reg::HCR, 0);
                    let (s, out) = mcufw::Serve::new(image, Instant::now());
                    app.mcufw = Some(s);
                    app.mcufw_out(out);
                }
                None => {
                    app.say("[zd1-linkd] HCR 0x21: rebooting into BL2\n");
                    app.link.reboot_to_bl2();
                }
            }
        }
        if let Some(s) = &mut app.mcufw {
            let out = s.tick(Instant::now());
            app.mcufw_out(out);
        }
        while let Some(e) = app.link.next_event() {
            app.mcu(e);
        }
        #[cfg(feature = "debug")]
        if let Some(traced) = &mut trace {
            let (n, log) = app.link.requests();
            for k in (*traced).max(n.saturating_sub(32))..n {
                let (t, r, a) = log[k % 32];
                let what = ["write F", "read F", "write V", "read V"].get(t as usize).copied().unwrap_or("?");
                println!("[zd1-linkd] MCU {what} 0x{r:02x} {a:04x}");
            }
            *traced = n;
        }
        if let Ok(l) = &listener {
            app.accept(l);
        }
        app.read_clients();
        app.pump_tunnel();
        if last_net.elapsed() >= Duration::from_secs(1) {
            last_net = Instant::now();
            let n = net_state();
            if n != app.net {
                app.publish_net(n);
            }
            let m = mtime(zd1_settings::FILE); // set from a shell (zd1-settings): the name again
            if m != settings_mtime {
                settings_mtime = m;
                app.publish_name();
            }
            app.reap_update();
            app.push_state();
            if app.asked_at.is_some_and(|t| t.elapsed() >= mcufw::ASK_LAPSES) {
                app.asked_at = None;
                let _ = std::fs::remove_file(mcufw::ASKED);
                app.say("[zd1-linkd] the MCU didn't go to its bootloader (nobody allowed it): the ask lapsed\n");
            }
        }
        if app.link.activity() != before {
            last_activity = timers(app.link.mmio()).now();
        }
        let quiet = timers(app.link.mmio()).us_since(last_activity);
        if app.link.rx_busy() && quiet > 100_000 {
            // bytes lost (the RX FIFO overran while we were away): the MCU misses the write's echo and sends it again
            app.link.drop_partial();
            app.say("[zd1-linkd] a request half received, then nothing for 100 ms: dropped (bytes lost?)\n");
        }
        if (app.link.busy() && quiet < 20_000) || quiet < 3_000 || app.mcufw.is_some() {
            unsafe {
                libc::sched_yield();
            } // mid-transfer: keep the bytes flowing
        } else {
            std::thread::sleep(Duration::from_millis(1)); // one tick
        }
    }
}
