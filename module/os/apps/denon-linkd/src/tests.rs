//! `core` and the real `Link` against a model of the stock PIC, written from its code (501app; addresses in
//! `stock`), not from ours: it drains with reg 0x00 alone, its receiver takes an idle byte inside a reply for data, it
//! counts the configuration's answers, and only follows a session, a volume and a play state in the order it would.

use crate::buttons::Button;
use crate::cne::{BOOT, Cne};
use crate::core::{Core, Out};
use crate::panel::{self, Panel};
use crate::stock::{self, Net, Play, session};
use crate::wps::{self, Outcome};
use dm870::Mmio;
use dm870::gpio::{self, Pin};
use dm870::spi_slave::BASE as SPI;
use dm870::uart::fifo;
use std::collections::VecDeque;
use std::time::{Duration, Instant};
use zd1_hostlink::{codec, msg};
use zd1_link::Link;

#[derive(Default)]
struct Slave {
    rx: VecDeque<u8>,
    tx: VecDeque<u8>,
    line: bool,
}

impl Mmio for Slave {
    fn r32(&mut self, pa: u32) -> u32 {
        match pa {
            a if a == SPI + fifo::RX_FILL => self.rx.len() as u32,
            a if a == SPI + fifo::TX_FREE => 63 - self.tx.len() as u32,
            _ => 0,
        }
    }
    fn w32(&mut self, pa: u32, v: u32) {
        if v & Pin::HostNireq.bit() != 0 {
            match pa {
                a if a == gpio::BASE + gpio::reg::HIGH => self.line = true,
                a if a == gpio::BASE + gpio::reg::LOW => self.line = false,
                a if a == gpio::BASE + gpio::reg::RELEASE => panic!("let go: the level would be the board's"),
                _ => {}
            }
        }
    }
    fn r8(&mut self, _: u32) -> u8 {
        self.rx.pop_front().unwrap()
    }
    fn w8(&mut self, _: u32, v: u8) {
        assert!(self.tx.len() < 63, "TX FIFO overrun");
        self.tx.push_back(v);
    }
}

/// The PIC, as far as the module sees it.
#[derive(Default)]
struct Pic {
    ready: bool,
    answers: Vec<String>, // to its 30 reads, by order
    airplay: bool,        // its source 6
    dlna: bool,           // its source 7
    standby: bool,        // DLNA wakes it, and it goes back to its source from before
    slept: u8,            // that source
    no_dlna: bool,        // doesn't change to it
    stream: bool,         // 0x51 said AirPlay
    volume: Option<u8>,
    play: String,
    net: [u8; 2],
    ip: String,
    title: Option<String>, // as the display has them
    artist: String,
    clock: Option<u64>,
    may_cut_power: bool,
    refuses: bool,
    deaf: bool,             // to the session
    dsp_waits: bool,        // starts its DSP before the 30 reads
    commands: Vec<Vec<u8>>, // on 0xF0, but for the display's lines
    off: bool,              // answers nothing there
    level: u8,
    max: u8,
    max_next: u8,
    source: u8,
    muted: u8,
    on: u8,
    dots: bool,  // on a preset, until something streams
    cable: bool, // the last address was the LAN's: locks the WPS page
    wps_key: bool,
    wps: Option<u8>, // its WPS page: 0, then the result
    v510: bool,      // presses its own select key twice at 0x51 = 2A
}

struct Rig {
    link: Link<Slave>,
    core: Core,
    pic: Pic,
    now: Instant,
    out: Vec<Out>,
}

fn stuff(b: &[u8]) -> Vec<u8> {
    b.iter()
        .flat_map(|&b| match b {
            0x27 => vec![0x27, 0x27],
            0xFF => vec![0x27, 0x01],
            b => vec![b],
        })
        .collect()
}

impl Rig {
    fn new() -> Rig {
        let mut link = Link::new(Slave::default());
        link.set_plain_host(true);
        Rig { link, core: Core::new(Cne::default()), pic: Pic::default(), now: Instant::now(), out: Vec::new() }
    }

    /// denon-linkd's loop, once.
    fn turn(&mut self) {
        let had = self.link.status_taken();
        let before = self.link.activity();
        self.link.poll();
        if self.link.status_taken() && !had {
            self.core.ready_taken(self.now);
            self.link.forget(0x45);
        }
        if self.link.activity() != before {
            self.core.pic_talks(self.now);
        }
        while let Some(e) = self.link.next_event() {
            if e.reg == 0x49 {
                self.link.forget(0x45);
            }
            self.core.pic(self.now, &e);
        }
        self.core.tick(self.now);
        self.out.extend(self.core.take());
        if self.link.status_taken()
            && self.link.queued() == 0
            && let Some((r, d)) = self.core.next_message(self.now)
        {
            assert!(self.link.notify(r, &d));
        }
        self.link.poll();
    }

    fn write_f(&mut self, r: u8, b0: u8, b1: u8) {
        self.link.mmio().rx.extend(stuff(&[0, r, b0, b1]));
        self.turn();
    }
    fn write_v(&mut self, r: u8, d: &[u8]) {
        let n = (d.len() as u16).to_le_bytes();
        self.link.mmio().rx.extend(stuff(&[&[2, r, n[0], n[1]], d].concat()));
        self.turn();
    }

    /// The PIC's receiver [0x11bb8]: idle bytes skipped only ahead of the reply; the first 01 or 03 starts it.
    fn receive(&mut self) -> Option<(u8, Vec<u8>)> {
        // we run on while it waits, not inside a reply: that has to be there whole
        let kind = (0..200)
            .map(|_| {
                self.link.poll();
                self.link.mmio().tx.pop_front().unwrap_or(0xFF)
            })
            .find(|b| matches!(b, 1 | 3))?;
        let mut clock = || self.link.mmio().tx.pop_front().unwrap_or(0xFF);
        let mut byte = || match clock() {
            0x27 => match clock() {
                1 => 0xFF,
                b => b,
            },
            b => b,
        };
        let r = byte();
        let n = if kind == 1 { 2 } else { byte() as usize | (byte() as usize) << 8 };
        assert!(n < 1100, "a length of {n}: out of step");
        Some((r, (0..n).map(|_| byte()).collect()))
    }

    /// It asks for a message though none waits.
    fn fetch(&mut self) {
        self.link.mmio().rx.extend([0xFF, 1, 0, 0, 0]);
        self.turn();
        self.receive();
    }

    /// The PIC's main loop while the request line is high.
    fn drain(&mut self) {
        for _ in 0..200 {
            self.turn();
            if !self.link.mmio().line {
                return;
            }
            self.link.mmio().rx.extend([0xFF, 1, 0, 0, 0]);
            self.link.poll();
            let (r, d) = self.receive().expect("the line is high and no reply: SPI Timeout");
            self.dispatch(r, &d);
        }
        panic!("the request line never drops");
    }

    fn dispatch(&mut self, r: u8, d: &[u8]) {
        match r {
            0x11 if d == [0x21, 0] => {
                self.pic.ready = true;
                self.write_f(0x49, 0, 1);
                if !self.pic.dsp_waits {
                    self.reads();
                }
            }
            0x45 => self.pic.answers.push(String::from_utf8(d.to_vec()).unwrap()),
            0x40 => match d {
                [3, 1, 1, 0] if !self.pic.deaf => {
                    let say = if self.pic.refuses { session::REFUSED } else { session::ALLOWED };
                    self.write_v(0x40, &[3, 1, 1, say]);
                }
                [3, 1, 1, 3] if !self.pic.deaf => {
                    self.pic.airplay = true;
                    if std::mem::replace(&mut self.pic.dlna, false) {
                        self.write_f(0x48, 0xB2, 0);
                        self.write_v(0x40, &[1, 1, 1, session::LEFT]);
                    }
                    self.write_f(0x48, 0xDF, 0);
                    self.write_v(0x40, &[3, 1, 1, session::STARTED]);
                }
                [1, 3, 1, v] if self.pic.dlna => self.pic.volume = Some(*v),
                [3, 3, 1, att] if self.pic.airplay && self.pic.stream => self.pic.volume = Some(*att),
                _ => {}
            },
            0x51 => {
                self.pic.stream = d == [0x2A, 0];
                if d == [0x2F, 0] {
                    assert!(self.pic.dlna, "DMR on another source");
                    // SOURCE_NAME, in the title's place
                    (self.pic.title, self.pic.artist) = (Some("DLNA".into()), String::new());
                }
                if d == [0x20, 0] {
                    assert!((3..=5).contains(&self.pic.source), "a station on another source");
                    self.pic.dots = false;
                }
                if self.pic.v510 {
                    self.write_f(0x48, 0xB3, 0);
                    self.write_f(0x48, 0xFA, 0);
                }
            }
            0x47 => {
                let s = String::from_utf8(d.to_vec()).unwrap();
                let at = s.find("<icon id=\"play\">").unwrap() + 16;
                self.pic.play = s[at..].split('<').next().unwrap().into();
            }
            0x32 => {
                self.pic.net = d.try_into().unwrap();
                if d[0] != b'0' {
                    self.pic.cable = d[1] == b'1';
                }
            }
            0x38 => self.pic.ip = String::from_utf8(d.to_vec()).unwrap(),
            // [handle_remote_command]: the text's length from the first byte; an ack for each
            0xF0 => {
                assert_eq!((d[0] as usize, d[1]), (d.len() - 1, 0));
                if !matches!(d[2], 0x1E | 0x1F) {
                    return self.remote(d[2], &d[3..]);
                }
                let text = String::from_utf8(d[3..3 + d[0] as usize - 2].to_vec()).unwrap();
                assert!(text.chars().all(|c| c <= '\u{FFFF}' && !c.is_control()), "the PIC can't decode it");
                match d[2] {
                    0x1E => self.pic.title = Some(text),
                    0x1F => self.pic.artist = text,
                    c => panic!("command {c:#x}"),
                }
                self.write_v(0xF0, &[3, 0, 0x51, d[2]]);
            }
            0xCF => self.pic.clock = std::str::from_utf8(&d[..10]).unwrap().parse().ok(),
            0xE2 => self.pic.may_cut_power = d[0] == 1,
            // the key as its main loop sees it, then [menu_wps_button]
            0xF1 => {
                assert_eq!(d[0], 0x0C);
                let was = std::mem::replace(&mut self.pic.wps_key, d[1] == 1);
                if !was && d[1] == 1 && self.pic.wps.is_none() && !self.pic.cable {
                    self.pic.wps = Some(0);
                    self.write_v(0x6C, b"\x01PBC");
                }
            }
            0x6A if self.pic.wps.is_some() => self.pic.wps = Some(d[1]),
            0x6A => {}
            0x00 if d.is_empty() => {} // nothing waits
            r => panic!("a message the PIC doesn't know: 0x{r:02x} {d:02x?}"),
        }
    }

    fn reads(&mut self) {
        self.pic.dsp_waits = false;
        for (name, _) in BOOT {
            self.write_v(0x45, &[&[b'R', name.len() as u8], name.as_bytes()].concat());
        }
    }

    /// Its commands and questions on reg 0xF0 [handle_remote_command, ui_refresh]: these alone, the rest is a mistake.
    fn remote(&mut self, c: u8, d: &[u8]) {
        self.pic.commands.push([&[c], d].concat());
        if self.pic.off {
            return;
        }
        let p = &mut self.pic;
        let answer = |s: &mut Rig, d: &[u8]| s.write_v(0xF0, &[&[d.len() as u8 + 1, 0], d].concat());
        match (c, d) {
            (0x00, [v]) => (p.level, p.muted) = (*v, 0),
            (0x03, [9]) if p.no_dlna => {}
            // [ui_update, source_changed]: from AirPlay with its goodbyes
            (0x03, [9]) => {
                let was = std::mem::replace(&mut p.airplay, false);
                (p.source, p.on, p.dlna, p.stream) = (9, 1, true, false);
                if was {
                    self.write_f(0x48, 0xDE, 0);
                    self.write_v(0x40, &[3, 1, 1, session::LEFT]);
                }
                for key in [0x9A, 0x04, 0x1E] {
                    self.write_f(0x48, key, 0);
                }
                self.write_v(0xF0, &[&[7u8, 0, 5, 9][..], b"DLNA"].concat());
                if std::mem::take(&mut self.pic.standby) {
                    (self.pic.dlna, self.pic.source) = (false, self.pic.slept);
                    self.write_f(0x48, 0xB2, 0);
                    self.write_v(0x40, &[1, 1, 1, session::LEFT]);
                    self.write_v(0xF0, &[4, 0, 5, self.pic.slept, b'i']);
                    if self.pic.slept == 3 {
                        self.write_f(0x52, 0, 0);
                    }
                }
            }
            (0x03, [id]) => p.source = *id,
            (0x0D, [2, v]) => p.max_next = *v,
            (0x0D, [0]) => p.max_next = 99,
            (0x0D, [1]) => p.max = p.max_next,
            (0x55, [m]) => p.muted = *m,
            (0x62, [on]) => p.on = *on,
            (0x10 | 0x13 | 0x16 | 0x31 | 0x32 | 0x33 | 0x5B | 0x5C, [_, ..]) | (0x22, [_, _]) | (0x1B, _) => {}
            (0x01 | 0x04 | 0x0E | 0x11 | 0x14 | 0x17 | 0x23 | 0x34 | 0x38 | 0x53 | 0x57 | 0x63 | 0x65 | 0x67, []) => {
                let (level, max, source, muted, on) = (p.level, p.max, p.source, p.muted, p.on);
                match c {
                    0x01 => answer(self, &[0x02, level, level, 0, u8::from(max != 99), max]),
                    0x04 => answer(self, &[0x05, source, b'A']),
                    0x53 => answer(self, &[0x54, muted]),
                    0x57 => answer(self, &[0x58, 38 + 11]),
                    0x63 => answer(self, &[0x64, on]),
                    0x34 => answer(self, &[0x35, 0, 12, 30, 1]),
                    _ => {}
                }
                return;
            }
            c => panic!("command {c:02x?}"),
        }
        let (level, max) = (self.pic.level, self.pic.max);
        answer(self, &[0x51, c]);
        if matches!(c, 0x00 | 0x0D) {
            answer(self, &[0x02, level, level, 0, u8::from(max != 99), max]);
        }
    }

    /// A key at the speaker chose another source than DLNA.
    fn leave_dlna(&mut self, id: u8) {
        (self.pic.dlna, self.pic.source) = (false, id);
        self.write_f(0x48, 0xB2, 0);
        self.write_v(0x40, &[1, 1, 1, session::LEFT]);
        self.write_v(0xF0, &[3, 0, 5, id]);
        self.drain();
    }

    /// The source key goes on to Preset `n`; its question comes a little later.
    fn to_preset(&mut self, n: u8) {
        if std::mem::replace(&mut self.pic.dlna, false) {
            self.write_v(0x40, &[1, 1, 1, session::LEFT]);
        }
        (self.pic.airplay, self.pic.stream, self.pic.source, self.pic.dots) = (false, false, 2 + n, true);
        for key in [0xB2, 0xBA] {
            self.write_f(0x48, key, 0);
        }
        self.write_v(0xF0, &[&[10, 0, 5, 2 + n], format!("Preset{n}").as_bytes()].concat());
        self.wait(1);
        self.write_f(0x52, n - 1, 0);
        self.drain();
    }

    fn leave(&mut self) {
        (self.pic.airplay, self.pic.stream) = (false, false);
        self.write_v(0x40, &[3, 1, 1, session::LEFT]);
        self.drain();
    }

    fn app(&mut self, id: u64, line: &str) {
        self.core.line(self.now, id, line);
        self.drain();
    }
    fn wait(&mut self, s: u64) {
        for _ in 0..s {
            self.now += Duration::from_secs(1);
            self.drain();
        }
    }
    /// The lines the receivers got since the last look.
    fn lines(&mut self) -> Vec<String> {
        std::mem::take(&mut self.out)
            .into_iter()
            .filter_map(|o| match o {
                Out::Except(_, l) | Out::To(_, l) => Some(l),
                _ => None,
            })
            .collect()
    }
    fn up() -> Rig {
        let mut r = Rig::new();
        r.drain();
        r.wait(3);
        r.out.clear();
        r
    }
}

#[test]
fn the_pic_gets_its_30_values_in_order() {
    let mut r = Rig::new();
    r.core.name(r.now, "Küche");
    r.core.net(Net { ip: "192.0.2.7".into(), wired: true, fixed: false });
    r.drain();
    assert!(r.pic.ready);
    let mut want: Vec<&str> = BOOT.iter().map(|b| b.1).collect();
    (want[9], want[24]) = ("K?che", "K?che");
    assert_eq!(r.pic.answers, want);
    assert_eq!((&r.pic.net, r.pic.ip.as_str()), (b"21", "192.0.2.7\0"));
}

#[test]
fn reads_with_bytes_lost_are_answered_all_the_same() {
    // the FIFO overran: only the tail of the reads came through
    let mut r = Rig::new();
    r.link.poll();
    r.link.mmio().rx.extend([1, 0x11, 0, 0]);
    r.link.poll();
    r.link.mmio().tx.clear();
    r.write_f(0x49, 0, 1);
    r.write_v(0x45, b"R\x20cneDeron/Con"); // shorter than it says
    r.drain();
    assert_eq!(r.pic.answers.len(), 30);
    // and none at all
    let mut r = Rig::new();
    r.link.poll();
    r.link.mmio().rx.extend([1, 0x11, 0, 0]);
    assert_eq!(r.receive(), Some((0x11, vec![0x21, 0])));
    r.write_f(0x49, 0, 1);
    r.wait(60);
    assert!(r.pic.answers.is_empty(), "it is silent: still at its DSP");
    r.fetch(); // it asks for messages: its reads are behind it
    r.wait(4);
    assert_eq!(r.pic.answers.len(), 30, "within the PIC's 9 s");
}

#[test]
fn later_reads_are_single_ones_and_writes_are_kept() {
    let mut r = Rig::up();
    r.pic.answers.clear();
    r.write_v(0x45, b"W\x12cneDeron/SleepTime60");
    r.write_v(0x45, b"R\x12cneDeron/SleepTime");
    r.write_v(0x45, b"R\x07unknown");
    r.drain();
    assert_eq!(r.pic.answers, ["60", ""]);
    assert!(!r.out.contains(&Out::Save), "not at every write");
    r.wait(6);
    assert_eq!(r.out.iter().filter(|o| **o == Out::Save).count(), 1);
    assert_eq!(Cne::parse(&r.core.cne.text()).get("cneDeron/SleepTime"), Some("60"));
    r.write_v(0x45, b"W\x14cneDeron/FriendynameKitchen");
    r.turn();
    assert!(r.out.contains(&Out::Name("Kitchen".into())));
    // a board strapped for another country
    r.write_v(0xF1, &[0x14, 2, 0, 0]);
    assert_eq!(r.core.cne.get("cneDeron/Country"), Some("2"));
}

#[test]
fn playing_switches_the_speaker_then_volume_and_play_state_count() {
    let mut r = Rig::up();
    assert!(r.core.hello().starts_with("audio off\n"));
    r.app(1, "session on airplay");
    r.app(1, "volume 50");
    assert_eq!(r.pic.volume, None, "nothing for a speaker that isn't ours");
    r.app(1, "state playing airplay");
    assert!(r.pic.airplay && r.pic.stream);
    assert_eq!(r.pic.volume, Some(120));
    assert_eq!(r.pic.play, "play");
    assert_eq!(r.lines(), ["volume 50", "yield airplay", "audio on"]);
    r.app(1, "volume 0");
    assert_eq!(r.pic.volume, Some(0xFF), "mute");
    r.app(1, "volume 100");
    assert_eq!(r.pic.volume, Some(0));
    r.app(1, "state paused airplay");
    assert_eq!(r.pic.play, "pause");
    r.app(1, "session off airplay");
    assert_eq!(r.pic.play, "empty");
}

#[test]
fn the_volume_set_at_the_speaker_reaches_the_senders_once() {
    let mut r = Rig::up();
    r.app(1, "state playing airplay");
    r.app(1, "volume 50");
    r.lines();
    r.write_v(0x40, &[3, 3, 1, 144]);
    assert_eq!(r.lines(), ["volume 40"]);
    r.pic.volume = None;
    r.app(1, "volume 40"); // the sender's echo
    assert_eq!(r.pic.volume, None, "not sent back");
    r.app(1, "volume 41");
    assert_eq!(r.pic.volume, Some(141));
    r.write_v(0x40, &[3, 3, 1, 0xF0]);
    assert_eq!(r.core.volume(), Some(0));
    for p in 1..=100 {
        assert_eq!(stock::volume_set(&stock::volume(p)), Some(p), "there and back");
    }
}

#[test]
fn a_burst_the_module_has_no_use_for_logs_no_line_each() {
    let mut r = Rig::up();
    r.out.clear();
    for _ in 0..50 {
        r.write_v(0xF0, &[7, 0, 2, 42, 42, 0, 1, 99]); // the state for Denon's app
        r.write_f(0xCE, 0x20, 0x1C);
    }
    let logs = r.out.iter().filter(|o| matches!(o, Out::Log(_))).count();
    assert_eq!(logs, 1, "0xCE once, the app's not at all");
}

#[test]
fn another_source_on_the_speaker_lets_the_sender_go_and_it_can_come_back() {
    let mut r = Rig::up();
    r.app(1, "session on airplay");
    r.app(1, "state playing airplay");
    r.lines();
    r.leave();
    assert_eq!(r.lines(), ["audio off"]);
    r.app(1, "state paused airplay"); // zd1-audio's answer to that
    assert!(!r.pic.airplay, "a pause doesn't take the speaker");
    r.app(1, "state playing airplay");
    assert!(r.pic.airplay);
    assert!(r.lines().contains(&"audio on".into()));
}

#[test]
fn a_pic_that_refuses_or_never_answers() {
    let mut r = Rig::up();
    r.pic.refuses = true;
    r.app(1, "state playing airplay");
    r.wait(20);
    assert!(!r.core.input() && !r.pic.airplay);
    r.pic.refuses = false;
    r.app(1, "state playing airplay");
    assert!(r.core.input(), "the next one asks again");

    let mut r = Rig::up();
    r.pic.deaf = true;
    r.app(1, "state playing airplay");
    r.wait(8);
    assert!(!r.core.input());
    r.wait(6);
    assert!(r.core.input(), "then without its word");
}

#[test]
fn keys_reach_the_receiver_in_front_only() {
    let mut r = Rig::up();
    r.app(1, "session on airplay");
    r.app(2, "session on spotify");
    r.app(1, "state playing airplay");
    r.app(2, "state playing spotify");
    assert!(r.lines().contains(&"yield spotify".into()));
    r.wait(2);
    for (code, key) in [(0xB0, "next"), (0xB1, "prev"), (0xB3, "playpause"), (0xFA, "play"), (0xB2, "pause")] {
        r.write_f(0x48, code, 0);
        assert_eq!(r.lines(), [format!("key {key} spotify")]);
    }
    r.write_f(0x48, 0x97, 0);
    assert!(r.lines().is_empty());
    r.app(1, "state paused airplay");
    assert_eq!(r.core.front().0, 2, "only the owner's stop counts");
    r.core.gone(2);
    r.app(2, "state stopped spotify");
    assert_eq!(r.core.front(), (0, 0));
}

#[test]
fn a_key_counts_once_when_steady() {
    let t = Instant::now();
    let at = |ms| t + Duration::from_millis(ms);
    let mut b = Button::default();
    let presses =
        |b: &mut Button, levels: &[(u64, bool)]| levels.iter().filter(|&&(ms, d)| b.pressed(at(ms), d)).count();
    assert_eq!(presses(&mut b, &[(0, true), (500, true)]), 0, "down since before we ran");
    assert_eq!(presses(&mut b, &[(600, false), (700, false)]), 0);
    assert_eq!(presses(&mut b, &[(800, true), (810, false), (820, true), (860, true)]), 0, "it bounces");
    assert_eq!(presses(&mut b, &[(871, true), (900, true), (5000, true)]), 1);
    assert_eq!(presses(&mut b, &[(5001, false), (5010, true), (5020, false), (5080, false)]), 0, "and at the release");
    assert_eq!(presses(&mut b, &[(6000, true), (6060, true)]), 1, "again");
}

#[test]
fn the_netlink_key_opens_bluetooth_pairing() {
    let mut r = Rig::up();
    let on = Out::Bluetooth("pairing on".into());
    r.app(1, "session on airplay");
    r.app(1, "state playing airplay");
    r.core.netlink(r.now);
    r.drain();
    assert!(r.out.contains(&on), "denon-bt keeps the wish for a stick");
    assert!(r.pic.airplay && !r.pic.dlna, "no adapter: the sender plays on");
    r.lines();
    r.app(2, "adapter");
    r.core.netlink(r.now);
    r.drain();
    assert!(!r.out.contains(&Out::Except(0, "audio off".into())), "it plays on there too");
    assert!(r.out.contains(&on) && r.pic.dlna && !r.pic.airplay, "where the adapter has power");
    assert_eq!(r.pic.title.as_deref(), Some("Bluetooth Pairing"));
    // a phone comes and plays
    r.app(2, "session on bluetooth");
    r.drain();
    assert_eq!(r.pic.title.as_deref(), Some("AirPlay"), "it came");
    r.app(2, "track bluetooth\tSong\tSinger");
    r.app(2, "state playing bluetooth");
    r.drain();
    assert_eq!(r.pic.title.as_deref(), Some("Song"));
    // the phone plays: another one may pair, nothing stops
    r.lines();
    r.core.netlink(r.now);
    r.drain();
    assert!(r.pic.dlna && r.pic.title.as_deref() == Some("Song"));
    assert!(!r.lines().iter().any(|l| l.starts_with("audio") || l.starts_with("yield")));
}

#[test]
fn the_wps_key_starts_it_once_and_the_pic_hears_how_it_went() {
    let mut r = Rig::up();
    let runs = |r: &mut Rig| -> Vec<bool> {
        let out = std::mem::take(&mut r.out);
        out.iter().filter_map(|o| if let Out::Wps(on) = o { Some(*on) } else { None }).collect()
    };
    runs(&mut r);
    r.core.wps(r.now);
    r.drain();
    assert_eq!((r.pic.wps, r.pic.wps_key), (Some(0), true), "its page");
    assert_eq!(runs(&mut r), [true], "the page's own wish is the same one");
    r.wait(1);
    r.drain();
    assert!(!r.pic.wps_key, "and up again");
    r.core.wps_done(Outcome::Joined);
    r.drain();
    assert_eq!(r.pic.wps, Some(0x30));
    // left at the speaker
    r.pic.wps = None;
    r.core.wps(r.now);
    r.drain();
    r.pic.wps = None;
    r.write_v(0x6C, b"\x01OFF");
    r.write_v(0x6C, b"\x01OFF");
    assert_eq!(runs(&mut r), [true, false]);
    r.core.wps(r.now);
    assert_eq!(runs(&mut r), [], "not before the last one is over");
    r.core.wps_done(Outcome::Stopped);
    // the key again stops it; the time is up
    for (o, code) in [(Outcome::Stopped, 0x31), (Outcome::TimedOut, 0x35), (Outcome::Failed, 0x31)] {
        r.wait(1);
        r.drain();
        r.core.wps(r.now);
        r.drain();
        r.core.wps(r.now);
        r.drain();
        assert_eq!(runs(&mut r), [true, false]);
        r.core.wps_done(o);
        r.drain();
        assert_eq!(r.pic.wps.take(), Some(code));
    }
    // with a LAN cable the PIC keeps its page shut: without
    r.core.net(Net { ip: "192.0.2.5".into(), wired: true, fixed: false });
    r.drain();
    r.core.wps(r.now);
    r.drain();
    assert_eq!((runs(&mut r), r.pic.wps), (vec![true], None));
    r.core.wps_done(Outcome::Joined);
    r.drain();
    // the cable pulled, no network yet: its page opens; the network's state is back if nothing comes of it
    for o in [Outcome::TimedOut, Outcome::Joined] {
        r.core.net(Net { ip: "192.0.2.5".into(), wired: true, fixed: false });
        r.drain();
        r.core.net(Net::default());
        r.wait(1);
        r.drain();
        assert!(r.pic.cable && r.pic.net == *b"00");
        r.core.wps(r.now);
        r.drain();
        assert_eq!((runs(&mut r), r.pic.wps), (vec![true], Some(0)));
        r.core.wps_done(o);
        r.wait(1);
        r.drain();
        assert_eq!(r.pic.net, if o == Outcome::Joined { *b"32" } else { *b"00" });
        r.pic.wps = None;
    }
    r.core.net(Net { ip: "192.0.2.6".into(), wired: false, fixed: false });
    r.drain();
    assert_eq!(r.pic.net, *b"22");
    // from its menu; with a PIN not
    r.pic.wps = Some(0);
    r.write_v(0x6C, b"\x01PINHome");
    r.drain();
    assert_eq!((runs(&mut r), r.pic.wps), (vec![], Some(0x31)));
    r.write_v(0x6C, b"\x01PBC");
    r.turn();
    assert_eq!(runs(&mut r), [true]);
}

#[test]
fn a_wps_network() {
    let hex = |s: &str| zd1_text::hex(s.as_bytes());
    let cred = |auth: &str, ssid: &str, key: &str| {
        let a = |t: &str, v: String| format!("{t}{:04x}{v}", v.len() / 2);
        let c = a("1026", "01".into()) + &a("1045", hex(ssid)) + &a("1003", auth.into()) + &a("1027", hex(key));
        wps::network(&format!("WPS-CRED-RECEIVED {}", a("100e", c)))
    };
    let ieee = "f42c6fc52df0ebef9ebb4b90b38a5f902e83fe1b135a70e23aed762e9710a12e"; // 802.11's own example
    let net = Some(Ok(format!("wpa2 {ieee} IEEE")));
    assert_eq!(cred("0020", "IEEE", "password"), net);
    assert_eq!(cred("0022", "IEEE", "password\0"), net, "WPA and WPA2; the string's end counted");
    assert_eq!(cred("0020", "My Home", &ieee.to_uppercase()), Some(Ok(format!("wpa2 {ieee} My Home"))), "ready made");
    assert_eq!(cred("0001", "Cafe", ""), Some(Ok("open Cafe".into())));
    for bad in [cred("0020", "Home", "short"), cred("0002", "Home", "password"), cred("0020", "", "password")] {
        assert!(matches!(bad, Some(Err(_))));
    }
    assert!(matches!(wps::network("WPS-CRED-RECEIVED 100e00ff10"), Some(Err(_))), "cut off");
    assert_eq!(wps::network("WPS-SUCCESS "), None);
    assert_eq!(wps::over("WPS-SUCCESS "), Some(Outcome::Joined));
    assert_eq!(wps::over("WPS-TIMEOUT Requested operation timed out"), Some(Outcome::TimedOut));
    assert_eq!(wps::over("WPS-FAIL msg=8 config_error=18"), Some(Outcome::Failed));
    assert_eq!(wps::over("WPS-AP-AVAILABLE-PBC "), None);
}

#[test]
fn nobody_pairs_and_the_display_stops_saying_so() {
    let mut r = Rig::up();
    r.app(2, "adapter");
    r.core.netlink(r.now);
    r.drain();
    assert_eq!(r.pic.title.as_deref(), Some("Bluetooth Pairing"));
    r.wait(181);
    r.drain();
    assert_eq!(r.pic.title.as_deref(), Some("Bluetooth"));
}

fn unlock(r: &mut Rig, id: u64, seq: u16) {
    let m = codec::encode_msg(&msg::Unlock).unwrap();
    r.app(id, &format!("host {seq} {}", zd1_text::hex(&m)));
}
fn answer(line: &str) -> (u16, String) {
    let mut w = line.split(' ').skip(1);
    let seq = w.next().unwrap().parse().unwrap();
    (seq, codec::decode(&zd1_text::unhex(w.next().unwrap()).unwrap()).unwrap().name().to_string())
}

#[test]
fn a_pairing_takes_a_press_at_the_speaker() {
    let mut r = Rig::up();
    unlock(&mut r, 7, 42);
    assert!(r.pic.airplay, "the PIC sends the key only then");
    r.wait(2);
    r.out.clear();
    unlock(&mut r, 8, 1);
    assert_eq!(answer(&r.lines()[0]), (1, "Error".into()), "one at a time");
    r.write_f(0x48, 0xB0, 0);
    assert!(r.lines().is_empty(), "another key allows nothing");
    r.write_f(0x48, 0xB3, 0);
    r.turn();
    let out = std::mem::take(&mut r.out);
    let Some(Out::To(7, l)) = out.iter().find(|o| matches!(o, Out::To(..))) else { panic!("{out:?}") };
    assert_eq!(answer(l), (42, "Ok".into()));
    unlock(&mut r, 7, 43);
    r.out.clear();
    r.wait(31);
    assert_eq!(answer(&r.lines()[0]), (43, "Error".into()), "nobody came");
}

#[test]
fn power_off_saves_first() {
    let mut r = Rig::up();
    r.write_v(0x45, b"W\x12cneDeron/SleepTime90");
    r.write_f(0xE2, 0, 0);
    assert!(r.out.contains(&Out::Save));
    r.drain();
    assert!(r.pic.may_cut_power);
}

#[test]
fn only_the_whole_word_reaches_the_bootloader() {
    let mut r = Rig::up();
    r.write_f(0x28, 0x21, 0x07);
    assert!(!r.out.contains(&Out::Bl2));
    r.write_f(0x28, 0x21, 0x20);
    assert!(r.out.contains(&Out::Bl2));
    r.write_f(0x28, 0x24, 0x20);
    assert!(r.out.contains(&Out::Restart));
}

#[test]
fn the_clock_once_it_is_right() {
    let mut r = Rig::up();
    r.core.time(r.now, 42);
    r.drain();
    assert_eq!(r.pic.clock, None);
    r.core.time(r.now, 1_800_000_001);
    r.drain();
    assert_eq!(r.pic.clock, Some(1_800_003_601), "the zone of the CnE: the PIC shows it as it is");
    // its zone, and a request [0xce]: answered with that zone's time, not only an hour later
    for (code, hours) in [(0x1C, 9), (0x0E, 0), (0x01, -12), (0x20, 12), (0x08, -5)] {
        r.write_f(0xCE, 0x20, code);
        r.write_f(0xCE, 0x22, 0);
        r.core.time(r.now, 1_800_000_002);
        r.drain();
        assert_eq!(r.pic.clock, Some(1_800_000_002u64.saturating_add_signed(hours * 3600)));
    }
    // asked for before ours is right: as soon as it is
    r.write_f(0xCE, 0x22, 0);
    r.core.time(r.now, 42);
    r.pic.clock = None;
    r.core.time(r.now, 1_800_000_003);
    r.drain();
    assert!(r.pic.clock.is_some());
}

#[test]
fn keys_nobody_pressed_do_nothing() {
    let mut r = Rig::up();
    r.pic.v510 = true;
    r.app(1, "session on airplay");
    // an iPod's keys, its source not being ours
    r.write_f(0x48, 0xB3, 0);
    assert!(!r.lines().iter().any(|l| l.starts_with("key")));
    r.app(1, "state playing airplay");
    assert!(r.pic.stream);
    assert!(!r.lines().iter().any(|l| l.starts_with("key")), "the PIC's own");
    // a person's, right after them and later
    r.write_f(0x48, 0xB3, 0);
    assert_eq!(r.lines(), ["key playpause airplay"]);
    r.wait(2);
    r.write_f(0x48, 0xFA, 0);
    assert_eq!(r.lines(), ["key play airplay"]);
    // nor do they allow a pairing
    let mut r = Rig::up();
    r.pic.v510 = true;
    unlock(&mut r, 7, 42);
    assert!(r.pic.stream);
    r.wait(2);
    assert!(!r.out.iter().any(|o| matches!(o, Out::To(..))), "nobody pressed anything");
    r.write_f(0x48, 0xB3, 0);
    let l = r.lines();
    assert_eq!(answer(l.iter().find(|l| l.starts_with("host")).unwrap()), (42, "Ok".into()));
}

#[test]
fn a_factory_reset_forgets_the_values() {
    let mut r = Rig::up();
    r.write_v(0x45, b"W\x12cneDeron/SleepTime90");
    r.write_f(0x28, 0x24, 0x21);
    assert!(r.out.contains(&Out::Save) && r.out.contains(&Out::Reset) && !r.out.contains(&Out::Restart));
    assert_eq!(r.core.cne.get("cneDeron/SleepTime"), Some("30"));
}

#[test]
fn every_message_fits_the_pics_receiver() {
    for p in [Play::Playing, Play::Paused, Play::Empty] {
        assert!(stock::fits(&stock::play_xml(p)));
    }
    assert!(stock::fits(&[b'x'; 48]), "the longest CnE value");
    let net = |ip: &str, wired, fixed| stock::net_status(&Net { ip: ip.into(), wired, fixed });
    assert_eq!(net("", true, false), *b"00");
    assert_eq!(net("192.0.2.1", false, false), *b"22");
    assert_eq!(net("192.0.2.1", false, true), *b"12");
    assert_eq!(net("169.254.1.1", true, false), *b"31");
}

#[test]
fn the_display_says_what_plays() {
    let mut r = Rig::up();
    r.app(1, "session on airplay");
    r.app(1, "track airplay\tToo early\tNobody");
    assert_eq!(r.pic.title, None, "the display is another source's");
    r.app(1, "track airplay\t\t");
    r.app(1, "state playing airplay");
    assert_eq!((r.pic.title.as_deref(), r.pic.artist.as_str()), (Some("AirPlay"), ""));
    r.app(1, "track airplay\tDon\u{2019}t Stop \u{1F600}\tDie \u{c4}rzte");
    assert_eq!((r.pic.title.as_deref(), r.pic.artist.as_str()), (Some("Don't Stop"), "Die \u{c4}rzte"));
    // the same again costs the PIC nothing
    r.pic.title = None;
    r.app(1, "track airplay\tDon\u{2019}t Stop \u{1F600}\tDie \u{c4}rzte");
    assert_eq!(r.pic.title, None);
    // one without an artist clears the last one's
    r.app(1, "track airplay\tNews");
    assert_eq!((r.pic.title.as_deref(), r.pic.artist.as_str()), (Some("News"), ""));
    // another receiver's track waits until it is in front
    r.app(2, "session on spotify");
    r.app(2, "track spotify\tSong\tBand");
    assert_eq!(r.pic.title.as_deref(), Some("News"));
    r.app(2, "state playing spotify");
    assert_eq!((r.pic.title.as_deref(), r.pic.artist.as_str()), (Some("Song"), "Band"));
    // back from another source: written again
    r.leave();
    r.pic.title = None;
    r.app(2, "state paused spotify");
    r.app(2, "state playing spotify");
    assert_eq!(r.pic.title.as_deref(), Some("Song"));
}

#[test]
fn a_long_title_is_cut_at_a_character() {
    for text in ["x".repeat(300), "\u{e4}'".repeat(100), "\u{4e2d}".repeat(100)] {
        let m = stock::line(stock::Line::Title, &text);
        assert!(stock::fits(&m) && m.len() > 30, "{}", m.len());
        assert!(text.starts_with(std::str::from_utf8(&m[3..]).unwrap()));
        assert_eq!(m[0] as usize, m.len() - 1);
    }
    assert_eq!(stock::line(stock::Line::Title, "AirPlay"), b"\x09\x00\x1eAirPlay", "as the stock app");
    assert_eq!(stock::line(stock::Line::Artist, "\u{1F600}"), [2, 0, 0x1F]);
}

#[test]
fn a_message_from_the_shell() {
    let mut r = Rig::up();
    r.app(9, "pic f0 09001e416972506c6179");
    assert_eq!(r.pic.title.as_deref(), Some("AirPlay"));
}

#[test]
fn a_pic_left_waiting_by_a_program_before_us_gets_a_reply() {
    // it asked, then the program was restarted: it only clocks (idle bytes, which the slave drops) until a reply
    fn waits(r: &mut Rig) -> Vec<u8> {
        let mut got = Vec::new();
        for _ in 0..80 {
            r.link.poll();
            got.extend((0..16).filter_map(|_| r.link.mmio().tx.pop_front()).filter(|&b| b != 0xFF));
            if got.len() >= 4 {
                break;
            }
        }
        got
    }
    assert_eq!(waits(&mut Rig::new()), [1, 0x11, 0x21, 0], "our ready");
    assert_eq!(waits(&mut Rig::up()), [3, 0, 0, 0], "nothing to say: that ends the wait all the same");
    // the program knows that the PIC was greeted: no second ready, which would make it start over
    let mut r = Rig::new();
    r.link.assume_status_taken();
    assert_eq!(waits(&mut r), [3, 0, 0, 0]);
    // a PIC that doesn't clock is told nothing
    let mut r = Rig::up();
    for _ in 0..1000 {
        r.link.poll();
    }
    assert!(r.link.mmio().tx.iter().all(|&b| b == 0xFF));
}

/// The newest `panel` line's value of `key`, for client 5.
fn panel_of(lines: &[String], key: &str) -> Option<String> {
    let l = lines.iter().rev().find(|l| l.starts_with("panel "))?.lines().next()?;
    l.split(' ').find_map(|p| p.strip_prefix(key)?.strip_prefix('=')).map(String::from)
}

#[test]
fn the_page_hears_what_the_speaker_does() {
    let mut r = Rig::up();
    assert!(r.pic.commands.is_empty(), "nobody asks the PIC for nothing");
    (r.pic.level, r.pic.max, r.pic.source, r.pic.on) = (22, 99, 1, 1);
    r.app(5, "subscribe panel");
    let l = r.lines();
    let is = |k: &str, v: &str| assert_eq!(panel_of(&l, k).as_deref(), Some(v), "{k}");
    for (k, v) in [("answers", "on"), ("volume", "22"), ("source", "aux"), ("mute", "off"), ("power", "on")] {
        is(k, v);
    }
    is("zone", "1");
    is("summer", "on");
    is("clock", "auto");
    // turned at the speaker
    r.write_v(0xF0, &[6, 0, 2, 30, 30, 0, 0, 99]);
    r.turn();
    assert_eq!(panel_of(&r.lines(), "volume").as_deref(), Some("30"));
    r.wait(5);
    assert!(r.lines().is_empty(), "the same again is no news");
    r.app(1, "session on airplay");
    r.app(1, "state playing airplay");
    r.app(1, "track airplay\tSong\tBand");
    assert!(r.lines().last().unwrap().ends_with("\nnow airplay\tSong\tBand"));
}

#[test]
fn the_page_moves_the_speaker() {
    let mut r = Rig::up();
    (r.pic.max, r.pic.on) = (99, 1);
    r.app(5, "subscribe panel");
    r.pic.commands.clear();
    r.app(5, "panel volume 50");
    assert_eq!(r.pic.level, 49, "0-99, its own scale, while another source plays");
    r.app(5, "panel max 60");
    assert_eq!(r.pic.max, 60, "both messages arrive");
    r.app(5, "panel max 99");
    assert_eq!(r.pic.max, 99);
    r.app(5, "panel mute on");
    r.app(5, "panel source aux");
    r.app(5, "panel power off");
    let l = r.lines();
    for (k, v) in [("mute", "on"), ("source", "aux"), ("power", "off")] {
        assert_eq!(panel_of(&l, k).as_deref(), Some(v), "{k}");
    }
    let sent = r.pic.commands.len();
    for bad in ["max 3", "source tape", "clock 25:00", "zone 13", "brightness 4", "volume", "nothing"] {
        r.app(5, &format!("panel {bad}"));
    }
    assert_eq!(r.pic.commands.len(), sent, "nothing half understood is sent");
    assert_eq!(r.pic.level, 49, "`volume` without a number isn't 0");
    // our own source
    r.pic.commands.clear();
    r.app(5, "panel source net");
    assert!(r.pic.airplay);
    r.app(5, "panel volume 50");
    assert_eq!((r.pic.volume, r.pic.commands.len()), (Some(120), 0), "through AirPlay's volume");
    assert!(r.lines().contains(&"volume 50".into()), "the phone's slider follows");
    r.app(1, "session on spotify");
    r.lines();
    r.app(5, "press next");
    assert!(r.lines().contains(&"key next spotify".into()));
}

#[test]
fn a_zone_from_the_page_moves_the_clock() {
    let mut r = Rig::up();
    r.app(5, "panel zone 9");
    assert_eq!(r.pic.commands, [[0x32, 3 + 38]]);
    r.core.time(r.now, 1_800_000_000);
    r.drain();
    assert_eq!(r.pic.clock, Some(1_800_000_000 + 9 * 3600));
}

#[test]
fn an_open_page_finds_the_speaker_again() {
    let mut r = Rig::up();
    (r.pic.level, r.pic.max, r.pic.off) = (22, 99, true);
    r.app(5, "subscribe panel");
    r.wait(6);
    assert_eq!(panel_of(&r.lines(), "answers").as_deref(), Some("off"));
    r.pic.off = false;
    r.wait(26);
    let l = r.lines();
    assert_eq!(panel_of(&l, "answers").as_deref(), Some("on"));
    assert_eq!(panel_of(&l, "volume").as_deref(), Some("22"));
    assert_eq!(r.core.volume(), Some(22), "nobody but the PIC knows it before a receiver plays");
}

#[test]
fn a_pic_that_is_off_does_nothing_late() {
    let mut r = Rig::up();
    r.pic.off = true;
    r.app(5, "subscribe panel");
    r.wait(6);
    assert_eq!(panel_of(&r.lines(), "answers").as_deref(), Some("off"));
    // it doesn't even fetch: the messages wait, then go
    r.core.line(r.now, 5, "panel volume 90");
    for _ in 0..6 {
        r.now += Duration::from_secs(1);
        r.core.tick(r.now);
    }
    assert_eq!(r.core.next_message(r.now), None);
    r.pic.off = false;
    r.write_v(0xF0, &[3, 0, 0x64, 1]);
    r.turn();
    assert_eq!(panel_of(&r.lines(), "answers").as_deref(), Some("on"));
}

#[test]
fn a_new_name_reaches_the_display_and_doesnt_come_back() {
    let mut r = Rig::up();
    r.app(5, "subscribe panel");
    r.pic.commands.clear();
    r.pic.on = 1;
    r.wait(3);
    r.core.name(r.now, "Kitchen");
    r.drain();
    assert_eq!(r.pic.commands, [b"\x1bKitchen".to_vec()]);
    r.write_v(0x45, b"W\x14cneDeron/FriendynameKitchen");
    r.turn();
    assert!(!r.out.iter().any(|o| matches!(o, Out::Name(_))), "or every receiver would start again");
}

#[test]
fn every_panel_value_goes_there_and_back() {
    let mut p = Panel::default();
    for (i, l) in panel::LANGUAGES.iter().enumerate() {
        assert_eq!(panel::commands("language", l).unwrap(), [[3, 0, 0x13, i as u8]]);
        assert!(p.take(&[3, 0, 0x15, i as u8]));
        assert!(p.text().contains(&format!(" language={l}")));
    }
    for h in -12..=12i64 {
        let m = &panel::commands("zone", &h.to_string()).unwrap()[0];
        assert!(p.take(&[3, 0, 0x58, m[3]]) && p.zone == Some(h));
    }
    for (k, v) in panel::DEFAULTS {
        assert!(panel::commands(k, v).is_some_and(|m| m.iter().all(|m| stock::fits(m))), "{k}");
    }
    assert!(!p.take(&[]) && !p.take(&[2, 0, 0x02]) && !p.take(&[3, 0, 0x51, 0x1E]));
}

#[test]
fn a_pic_slow_to_start_gets_every_value_in_its_place() {
    // the cold start of 2026-12-28: ready, then two minutes at its DSP; a phone picks the speaker meanwhile
    let mut r = Rig::new();
    r.pic.dsp_waits = true;
    assert!(r.core.needs_clock(), "or it waits for good");
    // an answer from an earlier round is still with the link
    r.link.notify(0x45, b"old");
    r.link.mmio().rx.extend([1, 0x11, 0, 0]);
    r.turn();
    r.link.mmio().tx.clear();
    r.write_f(0x49, 0, 1);
    for _ in 0..20 {
        r.now += Duration::from_secs(1);
        r.turn(); // it fetches nothing
    }
    r.core.line(r.now, 1, "session on airplay");
    r.core.line(r.now, 1, "state playing airplay");
    r.core.line(r.now, 1, "volume 14");
    assert!(!r.core.needs_clock(), "the receiver's own");
    for _ in 0..90 {
        r.now += Duration::from_secs(1);
        r.turn();
    }
    assert!(r.pic.answers.is_empty());
    r.reads();
    r.wait(4);
    let want: Vec<&str> = BOOT.iter().map(|b| b.1).collect();
    assert_eq!(r.pic.answers, want);
    assert!(r.pic.airplay && r.pic.stream, "asked again");
    assert_eq!(r.pic.volume, Some(206), "the phone's volume, not the loudest");
    assert!(!r.core.needs_clock());
}

#[test]
fn the_pages_questions_wait_for_the_pics_configuration() {
    let mut r = Rig::new();
    r.pic.dsp_waits = true;
    r.app(5, "subscribe panel");
    r.drain();
    r.wait(30); // at its DSP
    assert!(r.pic.commands.is_empty(), "{:?}", r.pic.commands);
    r.reads();
    r.turn();
    let first = r.pic.commands.len();
    r.drain();
    assert_eq!(r.pic.answers.len(), 30);
    assert_eq!((first, r.pic.commands.len()), (0, 14), "asked behind the answers");
}

#[test]
fn bluetooth_plays_on_the_source_with_power_for_its_adapter() {
    let mut r = Rig::up();
    r.app(1, "session on bluetooth");
    r.app(1, "volume 50");
    r.app(1, "track bluetooth\tSong\tSinger");
    r.app(1, "state playing bluetooth");
    assert!(r.pic.dlna && !r.pic.airplay && r.core.input());
    assert_eq!((r.pic.volume, r.pic.play.as_str()), (Some(50), "play"));
    assert_eq!((r.pic.title.as_deref(), r.pic.artist.as_str()), (Some("Song"), "Singer"), "over the PIC's own line");
    assert!(r.lines().contains(&"audio on".into()));
    // the speaker's volume, in percent here
    r.write_v(0x40, &[1, 3, 1, 33]);
    assert_eq!(r.lines(), ["volume 33"]);
    // its own play key, which AirPlay's stream type presses, isn't expected here: a key is a person's
    r.write_f(0x48, 0xB3, 0);
    assert_eq!(r.lines(), ["key playpause bluetooth"]);
    r.app(1, "state paused bluetooth");
    r.app(1, "state playing bluetooth");
    assert_eq!(r.pic.title.as_deref(), Some("Song"), "again after a pause");
    r.lines();
    r.leave_dlna(5);
    assert_eq!(r.lines().iter().filter(|l| *l == "audio off").count(), 1);
    assert!(!r.core.input());
}

#[test]
fn from_airplay_to_bluetooth_and_back_the_speaker_stays_ours() {
    let mut r = Rig::up();
    r.app(1, "session on airplay");
    r.app(1, "volume 50");
    r.app(1, "state playing airplay");
    assert!(r.pic.airplay);
    r.lines();
    r.app(2, "session on bluetooth");
    r.app(2, "state playing bluetooth");
    assert!(r.pic.dlna && !r.pic.airplay);
    assert_eq!(r.pic.volume, Some(50));
    let l = r.lines();
    assert!(l.contains(&"yield bluetooth".into()) && !l.contains(&"audio off".into()), "{l:?}");
    assert!(!l.iter().any(|l| l.starts_with("key")), "the change's codes are no keys: {l:?}");
    r.app(1, "state paused airplay");
    r.app(1, "state playing airplay");
    assert!(r.pic.airplay && !r.pic.dlna && r.core.input());
    assert_eq!(r.pic.volume, Some(120));
    let l = r.lines();
    assert!(!l.contains(&"audio off".into()) && !l.iter().any(|l| l.starts_with("key")), "{l:?}");
}

#[test]
fn with_an_adapter_the_speaker_rests_where_it_has_power() {
    let quiet = |r: &mut Rig, s: u64| {
        for _ in 0..s / 10 {
            r.app(2, "adapter");
            r.wait(10);
        }
    };
    let mut r = Rig::up();
    r.app(1, "session on airplay");
    r.app(1, "state playing airplay");
    quiet(&mut r, 600);
    assert!(r.pic.airplay, "somebody plays");
    r.app(1, "state paused airplay");
    quiet(&mut r, 280);
    assert!(r.pic.airplay, "a pause isn't the end");
    quiet(&mut r, 40);
    assert!(r.pic.dlna && !r.pic.airplay);
    r.app(1, "state playing airplay");
    assert!(r.pic.airplay, "and back");
    r.app(1, "state stopped airplay");
    r.app(1, "session off airplay");
    quiet(&mut r, 80);
    assert!(r.pic.dlna, "nobody is there: sooner");

    // without an adapter nothing of the kind
    let mut r = Rig::up();
    r.app(1, "state playing airplay");
    r.app(1, "state stopped airplay");
    r.wait(900);
    assert!(r.pic.airplay && !r.pic.dlna);
}

#[test]
fn a_pic_that_never_changes_to_dlna() {
    let mut r = Rig::up();
    r.pic.no_dlna = true;
    r.app(1, "state playing bluetooth");
    r.wait(8);
    assert!(!r.core.input());
    r.wait(20);
    assert!(r.core.input(), "then without its word, as with AirPlay");
}

#[test]
fn out_of_standby_bluetooth_takes_a_second_try() {
    let mut r = Rig::up();
    r.pic.standby = true;
    r.pic.on = 0;
    r.app(1, "subscribe panel"); // as denon-web does: whether it is in standby
    r.app(1, "panel source bluetooth");
    r.wait(6);
    assert!(r.pic.dlna && r.core.input());
    r.leave_dlna(5);
    r.wait(6);
    assert!(!r.pic.dlna, "a person's choice counts at once");
}

#[test]
fn the_source_keys_presets_play_the_radios_stations() {
    let mut r = Rig::up();
    (r.pic.max, r.pic.level) = (99, 20);
    r.app(9, "presets radio");
    assert_eq!(r.lines(), [""; 0]);
    r.to_preset(1);
    assert_eq!(r.lines(), ["key preset1 radio"]);
    r.app(9, "session on radio");
    r.app(9, "intent radio");
    r.app(9, "track radio\tEins\t");
    assert!(r.core.input() && r.pic.dots && r.pic.source == 3, "connecting: the dots stay");
    r.app(9, "state playing radio");
    r.app(9, "track radio\tSong\tEins");
    assert_eq!((r.pic.dots, r.pic.play.as_str(), r.pic.source), (false, "play", 3));
    assert_eq!((r.pic.title.as_deref(), r.pic.artist.as_str()), (Some("Song"), "Eins"));
    assert!(!r.pic.airplay && !r.pic.dlna, "it stays where the person put it");
    // its volume: by its own command, and its own word
    r.lines();
    r.app(2, "volume 50");
    assert_eq!((r.pic.level, r.pic.volume), (50, None));
    assert_eq!(r.lines(), ["volume 50"], "no echo");
    r.write_v(0xF0, &[7, 0, 2, 25, 25, 0, 0, 99]);
    assert_eq!(r.lines(), ["volume 25"]);
    // the next one: silence until the radio has it
    r.to_preset(2);
    let l = r.lines();
    assert_eq!(
        (&l[..], l.last().unwrap().as_str()),
        (&["key pause radio".to_string(), "audio off".into(), "key preset2 radio".into()][..], "key preset2 radio")
    );
    r.app(9, "intent radio");
    r.app(9, "state playing radio");
    assert!(r.core.input() && !r.pic.dots);
    // on to another source
    r.lines();
    r.pic.source = 1;
    r.write_v(0xF0, &[3, 0, 5, 1]);
    assert_eq!(r.lines(), ["audio off"]);
    r.app(9, "state stopped radio");
    // from the page: on DLNA
    r.app(9, "intent radio");
    r.app(9, "state playing radio");
    assert!(r.pic.dlna && r.core.input());
}

#[test]
fn a_station_from_the_page_wakes_the_speaker_and_plays_on() {
    for slept in [0, 3] {
        let mut r = Rig::up();
        (r.pic.standby, r.pic.on, r.pic.slept) = (true, 0, slept);
        r.app(1, "subscribe panel");
        r.lines();
        r.app(9, "session on radio");
        r.app(9, "intent radio");
        r.app(9, "state playing radio");
        r.wait(6);
        assert!(r.pic.dlna && r.core.input() && r.pic.play == "play");
        let l = r.lines();
        assert!(!l.iter().any(|l| l.starts_with("key") || l == "audio off"), "{slept}: {l:?}");
        // a person's key, then
        r.wait(4);
        r.write_f(0x48, 0xB2, 0);
        assert_eq!(r.lines(), ["key pause radio"]);
    }
}

#[test]
fn a_preset_chosen_before_the_radio_is_there() {
    let mut r = Rig::up();
    r.to_preset(3);
    r.lines();
    r.app(9, "presets radio");
    assert_eq!(r.lines(), ["key preset3 radio"]);
    r.app(9, "intent radio");
    r.app(9, "presets radio");
    assert!(!r.lines().contains(&"key preset3 radio".into()), "it has heard");
    // AirPlay takes over, and standby ends a preset, too
    r.app(1, "session on airplay");
    r.app(1, "state playing airplay");
    assert!(r.pic.airplay && r.core.input());
    r.to_preset(1);
    r.app(9, "intent radio");
    r.lines();
    r.write_v(0xF0, &[3, 0, 0x64, 0]);
    assert_eq!(r.lines(), ["audio off"]);
}

#[test]
fn levels_go_there_and_back() {
    for max in [10, 40, 99] {
        for l in 0..=max {
            assert_eq!(panel::level(panel::percent(l, max), max), l);
        }
    }
}
