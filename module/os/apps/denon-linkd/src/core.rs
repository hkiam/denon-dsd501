//! The link's logic: what the stock PIC writes and what the receivers say come in, messages for the PIC and lines for
//! the receivers come out. No I/O and no clock of its own, so the tests run it against a model of the PIC.

use crate::cne::{self, BOOT, Cne};
use crate::panel::{self, Panel};
use crate::stock::{self, Line, Net, Play, reg, session};
use crate::wps::Outcome;
use std::collections::VecDeque;
use std::time::{Duration, Instant};
use zd1_hostlink::{Err as HostErr, codec, msg};
use zd1_link::Event;
use zd1_link::spi::codec::config;
use zd1_link::spi::spec::player;

/// The PIC talks again and none of its reads came through by then (their bytes lost): answered all the same. Not a time
/// since its 0x49: ahead of the reads it starts its DSP, which took 2 minutes once [HW 2026-12-28], and answers it hasn't
/// asked for yet put every value in the next one's place (the volume at 100, the limit at 0).
const READS_WITHIN: Duration = Duration::from_secs(3);
/// What it says this soon after its 0x49 belongs to that.
const ACK_OVER: Duration = Duration::from_millis(100);
/// This long after the last of them the PIC's reads are single ones again.
const READS_OVER: Duration = Duration::from_secs(2);
/// A session question or start without an answer: again, this often, then on without the PIC's word.
const ANSWER: Duration = Duration::from_secs(3);
const TRIES: u32 = 4;
/// CnE writes come in bursts: to the flash once they have stopped.
const SETTLED: Duration = Duration::from_secs(5);
/// A person at the speaker confirms within this (zd1's own MCU firmware: the same).
const CONFIRM: Duration = Duration::from_secs(30);
/// The PIC's own play keys after [`stock::STREAM_AIRPLAY`] are through by then.
const OWN_KEYS: Duration = Duration::from_secs(1);
/// A command on reg 0xF0 without any word from the PIC: it isn't listening (off, or hung).
const PANEL_ANSWER: Duration = Duration::from_secs(4);
/// Then, while a page is open, the questions again.
const PANEL_AGAIN: Duration = Duration::from_secs(20);
/// Out of standby the PIC takes DLNA, and once awake goes back to the source it had before [HW 2026-12-28]: within this.
const WAKING: Duration = Duration::from_secs(8);
/// Nobody plays any more: the speaker goes to where the Bluetooth adapter has power, after this long; and after this
/// long while a sender is still connected and paused.
const REST: Duration = Duration::from_secs(60);
const REST_PAUSED: Duration = Duration::from_secs(300);
/// The Bluetooth receiver says again and again that it has an adapter.
const ADAPTER: Duration = Duration::from_secs(30);
/// How long the display speaks of pairing: as long as denon-bt keeps it open.
const PAIRING: Duration = Duration::from_secs(180);
const PAIRING_TITLE: &str = "Bluetooth Pairing"; // the PIC's own menus are English
/// The WPS key goes up for the PIC this long after it went down: one message each.
const KEY_HELD: Duration = Duration::from_millis(200);
/// The clock again.
const CLOCK: Duration = Duration::from_secs(3600);

/// What the caller has to do.
#[derive(Clone, Debug, PartialEq, Eq)]
pub enum Out {
    /// A line to one client.
    To(u64, String),
    /// A line to every client but this one (0: all).
    Except(u64, String),
    Log(String),
    /// The CnE file, and sync: before the next message goes to the PIC.
    Save,
    /// The speaker's name was changed at the speaker.
    Name(String),
    /// A host link request this logic doesn't answer: client, sequence number, message.
    Host(u64, u16, Vec<u8>),
    /// Into the bootloader (BL2).
    Bl2,
    /// The PIC resets the module: sync and restart.
    Restart,
    /// A factory reset asked for at the speaker: the settings, networks and pairings too.
    Reset,
    /// Start WPS (then [`Core::wps_done`]), or stop the one that runs.
    Wps(bool),
    /// A line for denon-bt's `/run/denon-bt`, as the page sends them.
    Bluetooth(String),
}

/// The PIC's configuration reads after ready.
#[derive(Clone, Copy, Debug, PartialEq)]
enum Reads {
    /// It hasn't started them.
    Idle,
    /// It took our ready, or said so (0x49), then; and when it first spoke again.
    Due(Instant, Option<Instant>),
    /// All 30 answered; the last read came then.
    Answered(Instant),
}

/// The PIC's source while the speaker is ours. Bluetooth's adapter has no power on AirPlay's ([`panel::to_dlna`]).
#[derive(Clone, Copy, Debug, PartialEq)]
enum Way {
    AirPlay,
    Dlna,
    /// A place of its source key where it waits for a radio station. We don't take it there: a person did, and there it
    /// stays, so the key goes on from it.
    Preset,
}

/// Whether we have the speaker, by our [`Way`].
#[derive(Clone, Copy, Debug, PartialEq)]
enum Session {
    Off,
    /// ASK or START sent (the code), when, and how often
    Waiting(u8, Instant, u32),
    On,
    /// the PIC never answered: we play as if it had
    Assumed,
}

/// Keys nobody pressed. At [`stock::STREAM_AIRPLAY`] the PIC's V510 runs its own select key twice [link_dispatch, 0x1410c]
/// and so writes play/pause and play: they must not reach a sender, nor allow a pairing. V508 doesn't.
#[derive(Clone, Copy, Debug, PartialEq)]
enum OwnKeys {
    None,
    /// the message is with the link, the PIC hasn't fetched it; so many keys to come
    Sent(u8),
    /// it has
    Until(Instant, u8),
}

#[derive(Clone, Copy, Debug, PartialEq)]
enum Wps {
    Off,
    On,
    /// told to stop: over with [`Core::wps_done`]
    Stopping,
}

struct Confirm {
    client: u64,
    seq: u16,
    until: Instant,
}

pub struct Core {
    pub cne: Cne,
    unsaved: Option<Instant>,
    out: Vec<Out>,
    outbox: VecDeque<(u8, Vec<u8>)>,
    reads: Reads,
    starting: bool, // the PIC hasn't its configuration yet
    session: Session,
    way: Way,
    waking: Option<Instant>,  // asked for DLNA out of standby
    adapter: Option<Instant>, // the Bluetooth receiver has one, it said then
    pairing: Option<Instant>, // asked for with the NetLink key; the display says so until then
    wps: Wps,
    wps_net: bool,           // the PIC has `NET_NO_CABLE` for it, not the network's state
    cable: bool,             // the PIC believes in a LAN cable
    wps_up: Option<Instant>, // the PIC hears then that the key is up
    preset: Option<u8>,      // the PIC is on this one, 1-3, and awake
    wanted: Option<u8>,      // its station: asked for, and the radio hasn't said a word yet
    idle: Option<Instant>,   // nobody has played since, where the adapter has no power
    own_keys: OwnKeys,
    volume: Option<u32>,
    net: Net,
    clock: Option<Instant>,
    zone: Option<i64>,                 // the PIC's word on its time zone; None: as the CnE has it
    owner: Option<String>,             // the source playing now
    front: (u8, u8),                   // the receiver in front and its state (zd1-spi `player`)
    senders: Vec<(u64, u8)>,           // receivers with a sender connected: (client, receiver)
    tracks: Vec<(u8, String, String)>, // per receiver: the title and artist its sender told
    shown: Option<(String, String)>,   // what the display has of them
    confirm: Option<Confirm>,
    panel: Panel,
    asked: Option<Instant>, // the first command or question the PIC hasn't answered
    silent: bool,           // it didn't
    ask_again: Option<Instant>,
    heard: bool,          // a word on reg 0xF0 since we run
    watchers: Vec<u64>,   // clients that want the panel and what plays (`subscribe panel`)
    told: String,         // what they have
    unknown: [bool; 256], // registers the PIC wrote that nothing here uses: said
}

impl Core {
    pub fn new(cne: Cne) -> Core {
        Core {
            cne,
            unsaved: None,
            out: Vec::new(),
            outbox: VecDeque::new(),
            reads: Reads::Idle,
            starting: true,
            session: Session::Off,
            way: Way::AirPlay,
            waking: None,
            adapter: None,
            pairing: None,
            wps: Wps::Off,
            wps_net: false,
            cable: false,
            wps_up: None,
            preset: None,
            wanted: None,
            idle: None,
            own_keys: OwnKeys::None,
            volume: None,
            net: Net::default(),
            clock: None,
            zone: None,
            owner: None,
            front: (player::NONE, player::STOPPED),
            senders: Vec::new(),
            tracks: Vec::new(),
            shown: None,
            confirm: None,
            panel: Panel::default(),
            asked: None,
            silent: false,
            ask_again: None,
            heard: false,
            watchers: Vec::new(),
            told: String::new(),
            unknown: [false; 256],
        }
    }

    // ---- what the caller takes ----

    pub fn take(&mut self) -> Vec<Out> {
        std::mem::take(&mut self.out)
    }

    /// The next message for the PIC. One at a time, when the link has none queued: the link keeps only the newest of a
    /// register, and here 30 answers on one register each count.
    pub fn next_message(&mut self, now: Instant) -> Option<(u8, Vec<u8>)> {
        if let OwnKeys::Sent(n) = self.own_keys {
            self.own_keys = OwnKeys::Until(now + OWN_KEYS, n); // the link is empty: the PIC has it
        }
        let m = self.outbox.pop_front();
        if m.as_ref().is_some_and(|m| m.0 == reg::STREAM_TYPE && m.1 == stock::STREAM_AIRPLAY) {
            self.own_keys = OwnKeys::Sent(2);
        }
        m
    }

    /// The module has the speaker.
    pub fn input(&self) -> bool {
        matches!(self.session, Session::On | Session::Assumed)
    }
    pub fn volume(&self) -> Option<u32> {
        self.volume.or(self.panel.volume.map(u32::from))
    }
    pub fn front(&self) -> (u8, u8) {
        self.front
    }
    /// A bit per receiver with a sender.
    pub fn senders(&self) -> u8 {
        self.senders.iter().fold(0, |m, &(_, p)| m | 1 << p)
    }
    /// The PIC's configuration reads are under way: the link must not be left alone, their bytes come without a pause.
    pub fn reading(&self) -> bool {
        match self.reads {
            Reads::Idle => false,
            Reads::Due(..) => true,
            Reads::Answered(_) => self.outbox.iter().any(|m| m.0 == reg::CONFIG),
        }
    }

    fn log(&mut self, s: impl Into<String>) {
        self.out.push(Out::Log(s.into()));
    }
    fn all(&mut self, s: impl Into<String>) {
        self.out.push(Out::Except(0, s.into()));
    }

    /// A message for the PIC. Of the registers that carry a state only the newest waits; the configuration's answers
    /// and the session's steps all go, in their order.
    fn send(&mut self, r: u8, data: Vec<u8>) {
        if !stock::fits(&data) {
            return self.log(format!("message on 0x{r:02x} too long for the PIC: {} B dropped", data.len()));
        }
        let volume = r == reg::SESSION && stock::is_volume(&data);
        if (r != reg::CONFIG && r != reg::SESSION) || volume {
            // commands share this register: a title doesn't replace an artist, "use it" not the value before it
            let command = |d: &[u8]| (d.get(2).copied(), d.get(3).filter(|_| d.get(2) == Some(&0x0D)).map(|k| k & 1));
            let same = |m: &(u8, Vec<u8>)| {
                m.0 == r && (!volume || stock::is_volume(&m.1)) && (r != reg::APP || command(&m.1) == command(&data))
            };
            if let Some(m) = self.outbox.iter_mut().find(|m| same(m)) {
                m.1 = data;
                return;
            }
        }
        self.outbox.push_back((r, data));
    }

    // ---- time ----

    pub fn tick(&mut self, now: Instant) {
        match self.reads {
            Reads::Due(_, Some(t)) if now >= t + READS_WITHIN => {
                self.log("the PIC's configuration reads didn't come through: answering them all the same");
                self.answer_reads(now);
            }
            Reads::Answered(t) if now >= t + READS_OVER => self.reads = Reads::Idle,
            _ => {}
        }
        if let Session::Waiting(code, t, n) = self.session
            && now >= t + ANSWER
        {
            if n < TRIES {
                self.session = Session::Waiting(code, now, n + 1);
                self.step(code);
            } else {
                self.log("the PIC doesn't answer the session: playing without its word");
                self.session = Session::Assumed;
                self.begin();
            }
        }
        self.rest(now);
        if self.pairing.is_some_and(|t| now >= t) {
            self.pairing = None;
            self.show_track();
        }
        if self.wps_up.is_some_and(|t| now >= t) {
            self.wps_up = None;
            self.send(reg::COMMAND, stock::WPS_UP.to_vec());
        }
        if self.unsaved.is_some_and(|t| now >= t + SETTLED) {
            self.unsaved = None;
            self.out.push(Out::Save);
        }
        if self.confirm.as_ref().is_some_and(|c| now >= c.until) {
            self.confirmed(false);
        }
        if self.asked.is_some_and(|t| now >= t + PANEL_ANSWER) {
            self.asked = None;
            self.silent = true;
            // not to be done minutes later, when it wakes
            self.outbox.retain(|m| m.0 != reg::APP || is_line(&m.1));
            self.ask_again = Some(now + PANEL_AGAIN);
        }
        if self.ask_again.is_some_and(|t| now >= t) {
            self.ask_again = None;
            self.ask_panel(now);
        }
        self.tell();
    }

    /// The clock, once it is right: `unix` from the system's time.
    pub fn time(&mut self, now: Instant, unix: u64) {
        const KNOWN: u64 = 1_700_000_000; // the module starts in 1970
        if unix > KNOWN && self.clock.is_none_or(|t| now >= t + CLOCK) {
            self.clock = Some(now);
            let cne = || stock::zone_number(self.cne.get(cne::TIME_ZONE)?.parse().ok()?);
            let hours = self.zone.or_else(cne).unwrap_or(0);
            self.send(reg::TIME, stock::time(unix.saturating_add_signed(hours * 3600)));
        }
    }

    // ---- the network ----

    pub fn net(&mut self, net: Net) {
        if net == self.net {
            return;
        }
        self.send(reg::NET_STATUS, stock::net_status(&net).to_vec());
        self.wps_net = false;
        if !net.ip.is_empty() {
            self.cable = net.wired;
        }
        if net.ip.is_empty() {
            self.all("net down");
        } else {
            self.send(reg::IP, [net.ip.as_bytes(), &[0]].concat());
            self.all(format!("net up {}", net.ip));
        }
        self.net = net;
    }

    // ---- the PIC ----

    /// The PIC has just taken our ready: its reads come within milliseconds.
    pub fn ready_taken(&mut self, now: Instant) {
        self.reads = Reads::Due(now, None);
        self.starting = true;
        self.outbox.retain(|m| m.0 != reg::APP || is_line(&m.1)); // for later: `ask_panel`
        self.asked = None;
    }
    /// It had it from a program before us: it is up.
    pub fn greeted(&mut self) {
        self.starting = false;
    }
    /// The PIC sent something, whatever it was.
    pub fn pic_talks(&mut self, now: Instant) {
        if let Reads::Due(t, first @ None) = &mut self.reads
            && now >= *t + ACK_OVER
        {
            *first = Some(now);
        }
    }
    /// The PIC's DSP takes its clock from our audio output, and the PIC waits for the DSP before it goes on ("Starting ...
    /// (57 %)") [dsp_init; HW 2026-12-28: it went on 3 s after the first output opened]. So something has to play until
    /// the PIC is up, unless a receiver does.
    pub fn needs_clock(&self) -> bool {
        self.starting && self.owner.is_none()
    }

    pub fn pic(&mut self, now: Instant, e: &Event) {
        match (e.reg, e.v) {
            (reg::READY_ACK, false) if e.value == 0x0001 => {
                self.log("the PIC took our ready");
                // whatever an earlier round left would shift this one's answers
                self.outbox.retain(|m| m.0 != reg::CONFIG);
                self.ready_taken(now);
            }
            (reg::CONFIG, true) => self.config(now, e),
            (reg::SESSION, true) => self.session_code(now, e.payload()),
            (reg::DRC, false) => self.key(now, (e.value >> 8) as u8),
            // on its way back to DLNA after waking up at this one: the station that woke it goes on
            (reg::PRESET, false) if self.to_dlna() => {}
            (reg::PRESET, false) if e.value >> 8 < 3 => {
                let p = (e.value >> 8) as u8 + 1;
                (self.preset, self.wanted) = (Some(p), Some(p));
                self.log(format!("preset {p}: its station, please"));
                self.all(format!("key preset{p} radio"));
            }
            (reg::NTP, false) => match e.value.to_be_bytes() {
                [0x20, code] => match stock::zone(code) {
                    Some(h) if self.zone == Some(h) => {}
                    Some(h) => {
                        self.log(format!("the PIC's time zone is UTC{h:+}"));
                        self.zone = Some(h);
                    }
                    None => self.log(format!("the PIC's time zone 0x{code:02x}: not known")),
                },
                [0x22, _] => self.clock = None, // at the next `time`, if ours is right by then
                _ => self.log(format!("clock request 0x{:04x}: not used", e.value)),
            },
            (reg::COMMAND, true) => match e.payload() {
                [0x14, cc, ..] => {
                    self.log(format!("the PIC's country is {cc}"));
                    self.store(now, cne::COUNTRY, &cc.to_string());
                }
                p => self.log(format!("PIC command {p:02x?}: not used")),
            },
            (reg::WPS, true) => match e.payload() {
                [1, b'P', b'B', b'C', ..] if self.wps == Wps::Off => self.wps_start(),
                [1, b'P', b'B', b'C', ..] => {} // its page, opened by our key
                [1, b'O', b'F', b'F', ..] => self.wps_stop(),
                // a name may follow
                _ => {
                    self.log("WPS with a PIN: not done, only by push button");
                    self.send(reg::WPS_RESULT, stock::WPS_FAILED.to_vec());
                }
            },
            (reg::SHUTDOWN, false) => {
                self.log("the PIC is about to cut the power");
                self.unsaved = None;
                self.out.push(Out::Save);
                self.send(reg::SHUTDOWN, vec![1, 0]);
            }
            (reg::HCR, false) => match e.value {
                stock::HCR_BL2 => self.out.push(Out::Bl2),
                stock::HCR_RESTART => {
                    self.unsaved = None;
                    self.out.push(Out::Save);
                    self.out.push(Out::Restart);
                }
                stock::HCR_FACTORY => {
                    self.log("factory reset at the speaker");
                    self.cne = Cne::default();
                    self.unsaved = None;
                    self.out.push(Out::Save);
                    self.out.push(Out::Reset);
                }
                v => self.log(format!("HCR 0x{v:04x}: not used")),
            },
            // its receipt for a title: once a track
            (reg::APP, true) if e.payload() == [3, 0, 0x51, Line::Title as u8] => {
                self.panel_said();
                self.log("the display took the title")
            }
            (reg::APP, true) => {
                self.panel_said();
                let was_on = self.panel.on == Some(true);
                if !panel::receipt(e.payload()) {
                    self.panel.take(e.payload());
                }
                let on = self.panel.on != Some(false);
                if let Some(p) = panel::preset(e.payload()).or((!on).then_some(0))
                    && self.preset != Some(p).filter(|p| *p != 0)
                {
                    // from one to the next, too: silence until the new one's station
                    (self.preset, self.wanted) = (Some(p).filter(|p| *p != 0), None);
                    if self.way == Way::Preset {
                        self.left(now);
                    }
                }
                if self.way == Way::Preset && self.input() {
                    self.level();
                }
                match panel::is_dlna(e.payload()) {
                    // chosen at the speaker, too
                    Some(true) if self.way == Way::Dlna || self.session == Session::Off => {
                        self.way = Way::Dlna;
                        self.started();
                    }
                    Some(false) if self.way == Way::Dlna => self.left(now),
                    _ if self.way == Way::Dlna && was_on && self.panel.on == Some(false) => self.left(now),
                    _ => {}
                }
            }
            // Said once per register: a log line per message held the console long enough for the Ethernet driver to
            // lose its receiver [HW 2026-12-28]. Names and values may be secrets (a Wi-Fi key): only that there was
            // something.
            (r, v) => {
                if !std::mem::replace(&mut self.unknown[usize::from(r)], true) {
                    self.log(match v {
                        true => format!("PIC write 0x{r:02x}, {} B: not used (said once)", e.len),
                        false => format!("PIC write 0x{r:02x} = 0x{:04x}: not used (said once)", e.value),
                    });
                }
            }
        }
    }

    /// The configuration (reg 0x45): a read of the CnE, or a write.
    fn config(&mut self, now: Instant, e: &Event) {
        let Some(q) = config::parse(e.payload()) else {
            if matches!(self.reads, Reads::Due(..)) {
                return self.answer_reads(now); // one of the 30, with bytes lost
            }
            return self.log("a configuration request that makes no sense: dropped");
        };
        let name = String::from_utf8_lossy(q.name).into_owned();
        if !q.op.is_read() {
            let value = String::from_utf8_lossy(q.value).trim_end_matches('\0').to_string();
            if name == cne::HOST_VERSION {
                self.log(format!("the PIC's firmware is V{}", stock::ascii(&value, 8)));
            }
            // only a new one: ours, which it was told on reg 0xF0, comes back this way
            if self.store(now, &name, &value) && (name == cne::FRIENDLY_NAME || name == cne::DEVICE_NAME) {
                self.out.push(Out::Name(value));
            }
            return;
        }
        match self.reads {
            Reads::Due(..) => return self.answer_reads(now),
            Reads::Answered(_) if BOOT.iter().any(|(n, _)| *n == name) => {
                return self.reads = Reads::Answered(now); // answered already
            }
            _ => {}
        }
        let value = self.cne.get(&name).map(|v| v.as_bytes().to_vec());
        if value.is_none() {
            self.log(format!("configuration {name}: not known, answered empty"));
        }
        self.send(reg::CONFIG, value.unwrap_or_default());
    }

    /// All 30 at the first of them: the PIC writes them without waiting for one's echo or answer, and counts answers. So
    /// a request that lost a byte costs nothing.
    fn answer_reads(&mut self, now: Instant) {
        self.reads = Reads::Answered(now);
        for (name, _) in BOOT {
            let v = self.cne.get(name).unwrap_or_default().as_bytes().to_vec();
            self.send(reg::CONFIG, v);
        }
        self.log("the PIC's 30 configuration reads answered");
        self.starting = false;
        // a receiver was here before the PIC: it starts with another source, and takes a volume only once it has changed
        if self.session != Session::Off {
            self.outbox.retain(|m| ![reg::SESSION, reg::STREAM_TYPE, reg::PLAY_XML].contains(&m.0));
            self.session = Session::Off;
            self.shown = None;
            self.want(now, self.way);
        }
        self.ask_panel(now);
    }

    /// Whether it changed anything.
    fn store(&mut self, now: Instant, name: &str, value: &str) -> bool {
        match self.cne.set(name, value) {
            Ok(false) => false,
            Ok(true) => {
                self.unsaved = Some(now);
                true
            }
            Err(why) => {
                self.log(format!("configuration write dropped: {why}"));
                false
            }
        }
    }

    /// The speaker's name as the settings have it: what the PIC reads.
    pub fn name(&mut self, now: Instant, name: &str) {
        let n = stock::ascii(name, 31);
        self.store(now, cne::DEVICE_NAME, &n);
        // it read the old one at its start
        if self.store(now, cne::FRIENDLY_NAME, &n) && matches!(self.reads, Reads::Idle) && self.heard {
            self.send(reg::APP, panel::message(0x1B, n.as_bytes()));
        }
    }

    // ---- the page (apps/denon-web) ----

    fn panel_said(&mut self) {
        (self.asked, self.silent, self.heard) = (None, false, true);
        self.ask_again = None;
    }

    /// Messages for reg 0xF0 that the PIC answers.
    fn command(&mut self, now: Instant, messages: Vec<Vec<u8>>) {
        for m in messages {
            self.send(reg::APP, m);
        }
        self.asked = self.asked.or(Some(now));
    }

    /// All the page wants to know. Not before the PIC has its configuration ([`Core::answer_reads`] asks then): it gives
    /// up after 9 s, and at 900 us a byte the 14 ahead of the 30 answers took 3 of them [emulator: 23 of 30 by then].
    fn ask_panel(&mut self, now: Instant) {
        if !self.starting && !self.watchers.is_empty() {
            self.command(now, panel::QUESTIONS.map(panel::ask).to_vec());
        }
    }

    /// `panel KEY VALUE`: something on the speaker set from the page.
    fn panel(&mut self, now: Instant, arg: &str) {
        let (key, value) = arg.split_once(' ').unwrap_or((arg, ""));
        match key {
            // to our receivers, for as long as they have it: then it is theirs too
            "volume" if self.input() => {
                if let Ok(v) = value.parse::<u32>() {
                    self.set_volume(0, v);
                }
            }
            "volume" => {
                let Some(v) = value.parse::<u32>().ok().filter(|v| *v <= 100) else { return };
                self.command(now, panel::commands(key, &(v * 99 / 100).to_string()).unwrap_or_default());
                // or the next receiver would begin with the one from before
                self.volume = Some(v);
                self.all(format!("volume {v}"));
            }
            "source" if value == "net" => self.want(now, Way::AirPlay),
            "source" if value == "bluetooth" => self.want(now, Way::Dlna),
            "defaults" => {
                for (k, v) in panel::DEFAULTS {
                    self.command(now, panel::commands(k, v).unwrap_or_default());
                }
            }
            _ => match panel::commands(key, value) {
                Some(m) => {
                    self.command(now, m);
                    if key == "zone" {
                        // it moves its clock itself; the next time from us has to be that zone's
                        self.zone = value.parse().ok();
                        self.clock = None;
                    }
                }
                None => self.log(format!("panel {key}: no such key, or not a value for it")),
            },
        }
    }

    /// What the watchers don't have yet: `panel KEY=VALUE...`, `now RECEIVER<TAB>TITLE<TAB>ARTIST`.
    fn tell(&mut self) {
        if self.watchers.is_empty() {
            return;
        }
        let answers = if self.silent { "off" } else { "on" };
        let who = player::source_name(self.front.0).unwrap_or_default();
        let (title, artist) =
            self.tracks.iter().find(|t| t.0 == self.front.0).map(|t| (&*t.1, &*t.2)).unwrap_or_default();
        let s = format!("panel answers={answers}{}\nnow {who}\t{title}\t{artist}", self.panel.text());
        if s != self.told {
            for id in &self.watchers {
                self.out.push(Out::To(*id, s.clone()));
            }
            self.told = s;
        }
    }

    fn session_code(&mut self, now: Instant, p: &[u8]) {
        if let Some(v) = stock::volume_set(p) {
            // set at the speaker: the senders follow; one still waiting for the PIC is older than this
            self.outbox.retain(|m| m.0 != reg::SESSION || !stock::is_volume(&m.1));
            if self.volume != Some(v) {
                self.volume = Some(v);
                self.all(format!("volume {v}"));
            }
            return;
        }
        if p.starts_with(&session::DLNA_LEFT) {
            if self.way == Way::Dlna {
                self.left(now);
            }
            return;
        }
        match session::parse(p) {
            // of a session we left ourselves
            Some(_) if self.way == Way::Dlna => {}
            Some(session::ALLOWED) => {
                if matches!(self.session, Session::Waiting(session::ASK, ..)) {
                    self.session = Session::Waiting(session::START, now, 1);
                    self.send(reg::SESSION, session::message(session::START));
                }
            }
            Some(session::REFUSED) => {
                self.log("the PIC refuses the speaker");
                self.leave();
            }
            Some(session::STARTED) => self.started(),
            Some(session::LEFT) => self.left(now),
            _ => self.log(format!("PIC session message {p:02x?}: not used")),
        }
    }

    /// We want the speaker, this way. The receivers don't hear of a change of the way: it is ours before and after.
    fn want(&mut self, now: Instant, way: Way) {
        if self.session != Session::Off && self.way == way {
            return;
        }
        if self.session != Session::Off {
            self.forget_ours();
        }
        self.way = way;
        if way == Way::Preset {
            return self.started(); // it is there and waits
        }
        self.waking = (way == Way::Dlna && self.panel.on == Some(false)).then_some(now);
        // AirPlay's session has a question first, DLNA is a source to choose
        let code = if way == Way::AirPlay { session::ASK } else { session::START };
        self.session = Session::Waiting(code, now, 1);
        self.step(code);
    }

    /// A step into the session.
    fn step(&mut self, code: u8) {
        match self.way {
            Way::Preset => {}
            Way::AirPlay => self.send(reg::SESSION, session::message(code)),
            Way::Dlna => self.send(reg::APP, panel::to_dlna()),
        }
    }

    /// DLNA asked for, and not there yet.
    fn to_dlna(&self) -> bool {
        self.way == Way::Dlna && matches!(self.session, Session::Waiting(..))
    }

    /// The way of the receiver in front.
    fn way_of(&self, who: u8) -> Way {
        match who {
            // not one it only passes on its way out of standby
            player::RADIO if self.preset.is_some() && !self.to_dlna() => Way::Preset,
            player::BLUETOOTH | player::RADIO => Way::Dlna,
            _ => Way::AirPlay,
        }
    }

    fn started(&mut self) {
        if self.session != Session::On {
            let had = self.input();
            self.session = Session::On;
            if !had {
                self.log(match self.way {
                    Way::AirPlay => "the speaker is ours",
                    Way::Dlna => "the speaker is ours, with power for the Bluetooth adapter",
                    Way::Preset => "the speaker is ours, on a preset",
                });
            }
            self.begin();
        }
    }

    fn left(&mut self, now: Instant) {
        if self.way == Way::Dlna && matches!(self.session, Session::Waiting(..)) {
            return; // from before our question
        }
        if self.waking.take().is_some_and(|t| now < t + WAKING) && self.session != Session::Off {
            self.forget_ours();
            self.session = Session::Waiting(session::START, now, 1); // `tick` asks again
            return;
        }
        if self.session != Session::Off {
            self.log("the speaker went to another source");
            self.leave();
        }
    }

    /// The Bluetooth receiver has an adapter, or had one before its source lost the power.
    fn has_adapter(&self, now: Instant) -> bool {
        self.adapter.is_some_and(|t| now < t + ADAPTER)
    }

    /// Nobody plays on a source without power for the Bluetooth adapter: on to the one with, or no phone finds us.
    fn rest(&mut self, now: Instant) {
        let ours = self.input() && self.way == Way::AirPlay;
        let nobody = self.session == Session::Off && self.panel.source == Some("net") && self.panel.on == Some(true);
        if !self.has_adapter(now)
            || self.starting
            || self.confirm.is_some()
            || self.front.1 == player::PLAYING
            || !(ours || nobody)
        {
            self.idle = None;
            return;
        }
        let since = *self.idle.get_or_insert(now);
        if now >= since + if self.front.0 == player::NONE { REST } else { REST_PAUSED } {
            self.idle = None;
            self.log("nobody plays: over to Bluetooth");
            self.want(now, Way::Dlna);
        }
    }

    fn say_volume(&mut self, v: u32) {
        let m = match self.way {
            Way::AirPlay => stock::volume(v),
            Way::Dlna => stock::dlna_volume(v),
            // there it neither takes the senders' volume nor tells it: its own, as the page sets it
            Way::Preset => {
                let level = panel::level(v, self.panel.max.unwrap_or(99));
                return self.send(reg::APP, panel::message(0x00, &[level]));
            }
        };
        self.send(reg::SESSION, m);
    }

    /// On a preset the speaker's level is what the receivers hear of.
    fn level(&mut self) {
        let (Some(l), max) = (self.panel.volume, self.panel.max.unwrap_or(99)) else { return };
        // one of ours still waits: this is older
        let ours = self.outbox.iter().any(|m| m.0 == reg::APP && m.1.get(2) == Some(&0x00));
        if !ours && self.volume.map(|v| panel::level(v, max)) != Some(l) {
            let v = panel::percent(l, max);
            self.volume = Some(v);
            self.all(format!("volume {v}"));
        }
    }

    /// The speaker is ours: what streams (the PIC takes volume and keys only then), the volume, the play state.
    fn begin(&mut self) {
        if self.way == Way::AirPlay {
            self.send(reg::STREAM_TYPE, stock::STREAM_AIRPLAY.to_vec());
        }
        if self.way == Way::Preset {
            self.level(); // its own all the time
        } else if let Some(v) = self.volume {
            self.say_volume(v);
        }
        self.show_play();
        self.show_track();
        self.all("audio on");
    }

    fn leave(&mut self) {
        let had = self.input();
        self.session = Session::Off;
        self.forget_ours();
        if had {
            self.all("audio off");
        }
    }

    /// A volume or a start still waiting is for a session that is over; the next source writes its own lines.
    fn forget_ours(&mut self) {
        let dlna = panel::to_dlna();
        self.outbox.retain(|m| {
            ![reg::SESSION, reg::PLAY_XML, reg::STREAM_TYPE].contains(&m.0)
                && (m.0 != reg::APP || !(is_line(&m.1) || m.1 == dlna))
        });
        self.shown = None;
    }

    fn show_play(&mut self) {
        if self.input() {
            let p = match self.front.1 {
                player::PLAYING => Play::Playing,
                player::PAUSED => Play::Paused,
                _ => Play::Empty,
            };
            // on DLNA a pause ends what streams, and the PIC writes its source's name over the title
            if self.way == Way::Dlna && self.session == Session::On && p == Play::Playing {
                self.send(reg::STREAM_TYPE, stock::STREAM_DLNA.to_vec());
                self.shown = None;
            }
            if self.way == Way::Preset && p == Play::Playing {
                self.send(reg::STREAM_TYPE, stock::STREAM_RADIO.to_vec());
                self.shown = None;
            }
            self.send(reg::PLAY_XML, stock::play_xml(p));
            if self.way != Way::AirPlay {
                self.show_track();
            }
        }
    }

    /// The NetLink key: what the page's "new device" does. The adapter needs the source with power first; denon-bt keeps
    /// the wish until it is there. Whoever plays plays on, until a phone does.
    pub fn netlink(&mut self, now: Instant) {
        self.log("NetLink key: Bluetooth pairing");
        self.out.push(Out::Bluetooth("pairing on".into()));
        if self.has_adapter(now) && !self.starting {
            self.pairing = Some(now + PAIRING);
            self.want(now, Way::Dlna);
            self.show_track();
        }
    }

    /// The WPS key: once more stops it. The PIC shows its page, and that it is over; with a LAN cable it wouldn't, and WPS
    /// goes on without.
    pub fn wps(&mut self, now: Instant) {
        if self.wps != Wps::Off {
            return self.wps_stop();
        }
        self.wps_start();
        if !self.starting && !self.net.wired {
            if std::mem::take(&mut self.cable) {
                self.wps_net = true;
                self.send(reg::NET_STATUS, stock::NET_NO_CABLE.to_vec());
            }
            self.send(reg::COMMAND, stock::WPS_DOWN.to_vec());
            self.wps_up = Some(now + KEY_HELD);
        }
    }
    fn wps_start(&mut self) {
        self.log("WPS: press the router's key within 2 min");
        self.wps = Wps::On;
        self.out.push(Out::Wps(true));
    }
    fn wps_stop(&mut self) {
        if self.wps == Wps::On {
            self.wps = Wps::Stopping;
            self.out.push(Out::Wps(false));
        }
    }
    /// WPS is over.
    pub fn wps_done(&mut self, o: Outcome) {
        self.wps = Wps::Off;
        self.log(format!("WPS: {o:?}"));
        let r = match o {
            Outcome::Joined => stock::WPS_JOINED,
            Outcome::TimedOut => stock::WPS_TIMEOUT,
            Outcome::Failed | Outcome::Stopped => stock::WPS_FAILED,
        };
        self.send(reg::WPS_RESULT, r.to_vec());
        if o != Outcome::Joined && std::mem::take(&mut self.wps_net) {
            self.send(reg::NET_STATUS, stock::net_status(&self.net).to_vec());
        }
    }

    /// The title and artist of the receiver in front; its name while its sender hasn't said any (the stock module shows
    /// "AirPlay").
    fn show_track(&mut self) {
        let who = self.front.0;
        let pairing =
            self.pairing.is_some() && self.way == Way::Dlna && self.front != (player::BLUETOOTH, player::PLAYING);
        let was_pairing = self.shown.as_ref().is_some_and(|s| s.0 == PAIRING_TITLE);
        if !self.input() || (who == player::NONE && !pairing && !was_pairing) {
            return;
        }
        let (title, artist) = match self.tracks.iter().find(|t| t.0 == who) {
            _ if pairing => (PAIRING_TITLE.to_string(), String::new()),
            None if who == player::NONE => (stock::receiver(player::BLUETOOTH).to_string(), String::new()),
            Some((_, t, a)) => (t.clone(), a.clone()),
            None => (stock::receiver(who).to_string(), String::new()),
        };
        let was = self.shown.replace((title.clone(), artist.clone()));
        // the artist first: the PIC redraws at the title
        if was.as_ref().map(|w| &w.1) != Some(&artist) {
            self.send(reg::APP, stock::line(Line::Artist, &artist));
        }
        if was != Some((title.clone(), artist)) {
            self.send(reg::APP, stock::line(Line::Title, &title));
        }
    }

    fn key(&mut self, now: Instant, code: u8) {
        if stock::not_a_press(code) {
            return;
        }
        if matches!(stock::key(code), Some("play" | "playpause")) {
            match &mut self.own_keys {
                OwnKeys::Sent(n) if *n > 0 => return *n -= 1,
                OwnKeys::Until(t, n) if *n > 0 && now < *t => return *n -= 1,
                _ => {}
            }
        }
        if stock::key(code).is_some() && !self.input() {
            return; // for its other sources (an iPod in the dock), or its own doing while it changes to us
        }
        // on its way through the source it slept on [HW 2026-12-29]: that stopped the station which woke it
        if stock::key(code) == Some("pause") && self.waking.is_some_and(|t| now < t + WAKING) {
            return;
        }
        if self.confirm.is_some() && matches!(stock::key(code), Some("play" | "playpause")) {
            return self.confirmed(true);
        }
        let Some(key) = stock::key(code) else {
            if code == stock::DRC_JBCONNECT {
                self.reads = Reads::Idle; // its setup network instead of the configuration
                return self.log("JBConnect (the stock setup network) isn't there: zd1 wifi, or the web page");
            }
            return self.log(format!("PIC key 0x{code:02x}: not used"));
        };
        self.press(key);
    }

    /// A key for the receiver in front, or the only one with a sender.
    fn press(&mut self, key: &str) {
        let to = if self.front.0 != player::NONE {
            Some(self.front.0)
        } else if self.senders.len() == 1 {
            Some(self.senders[0].1)
        } else {
            None
        };
        match to.and_then(player::source_name) {
            Some(name) => self.all(format!("key {key} {name}")),
            None => self.log(format!("key {key}: no receiver in front")),
        }
    }

    // ---- the receivers (/run/zd1link: module/os/README.md) ----

    /// What a new client hears first.
    pub fn hello(&self) -> String {
        let mut s = format!("audio {}\n", if self.input() { "on" } else { "off" });
        if let Some(v) = self.volume {
            s += &format!("volume {v}\n");
        }
        s + &if self.net.ip.is_empty() { "net down\n".into() } else { format!("net up {}\n", self.net.ip) }
    }

    pub fn gone(&mut self, client: u64) {
        self.watchers.retain(|w| *w != client);
        self.senders.retain(|s| s.0 != client);
        if self.confirm.as_ref().is_some_and(|c| c.client == client) {
            self.confirm = None;
        }
        self.settle();
    }

    pub fn line(&mut self, now: Instant, client: u64, line: &str) {
        let (cmd, arg) = line.split_once(' ').unwrap_or((line, ""));
        let arg = arg.trim();
        match cmd {
            "intent" => self.intent(now, arg),
            "session" => {
                let (on, src) = arg.split_once(' ').unwrap_or((arg, "app"));
                let who = player::from_source(src);
                self.senders.retain(|&s| s != (client, who));
                if on == "on" {
                    self.senders.push((client, who));
                } else {
                    self.tracks.retain(|t| t.0 != who);
                }
                self.settle();
                if on == "on" && who == player::BLUETOOTH && self.pairing.take().is_some() {
                    self.show_track(); // whom it was for
                }
            }
            "state" => {
                let (st, src) = arg.split_once(' ').unwrap_or((arg, "app"));
                self.state(now, st, src);
            }
            "volume" => {
                if let Ok(v) = arg.parse::<u32>() {
                    self.set_volume(client, v);
                }
            }
            "panel" => self.panel(now, arg),
            "press" if matches!(arg, "playpause" | "play" | "pause" | "next" | "prev") => self.press(arg),
            "subscribe" if arg == "panel" => {
                self.watchers.push(client);
                self.told.clear();
                // on our first start the PIC tells all this by itself; nobody asks again unless something is missing
                if self.panel.volume.is_none() || self.panel.on.is_none() {
                    self.ask_panel(now);
                }
            }
            // SOURCE, TITLE, ARTIST, by tabs; no title: not known (any more)
            "track" => {
                let mut f = arg.split('\t').map(str::trim);
                let who = player::from_source(f.next().unwrap_or_default());
                let (title, artist) = (f.next().unwrap_or_default(), f.next().unwrap_or_default());
                self.tracks.retain(|t| t.0 != who);
                if !title.is_empty() {
                    self.tracks.push((who, title.into(), artist.into()));
                }
                if self.front.0 == who {
                    self.show_track();
                }
            }
            // `pic REG HEX`: a message as it is, to try one out from the shell (the socket is root's)
            "pic" => match arg.split_once(' ').map(|(r, h)| (u8::from_str_radix(r, 16), zd1_text::unhex(h.trim()))) {
                Some((Ok(r), Some(data))) => self.send(r, data),
                _ => self.log("pic: REG HEX"),
            },
            // the radio is there; it may have come after the PIC's question
            "presets" => {
                if let Some(p) = self.wanted {
                    self.out.push(Out::To(client, format!("key preset{p} radio")));
                }
            }
            // the Bluetooth receiver has an adapter, or had one: said again every few seconds
            "adapter" => self.adapter = Some(now),
            "log" => self.log(arg),
            "host" => self.host(now, client, arg),
            "try" | "mcu-update" => self.log(format!("{cmd}: the stock PIC can't: not done")),
            _ => self.log(format!("unknown command: {cmd}")),
        }
    }

    fn set_volume(&mut self, client: u64, v: u32) {
        let v = v.min(100);
        // the same again is a sender's echo of the speaker's own: the PIC has it
        if self.volume.replace(v) != Some(v) && self.input() {
            self.say_volume(v);
        }
        self.out.push(Out::Except(client, format!("volume {v}")));
    }

    /// Paused in front, its sender (or its app) gone: nobody in front.
    fn settle(&mut self) {
        if self.front.1 != player::PLAYING && self.front.0 != player::NONE && self.senders() & 1 << self.front.0 == 0 {
            self.set_front((player::NONE, player::STOPPED));
        }
    }

    fn set_front(&mut self, f: (u8, u8)) {
        let was = self.front;
        self.front = f;
        if f.1 != was.1 {
            self.show_play();
        }
        if f.0 != was.0 {
            self.show_track();
        }
    }

    /// A receiver picked on a phone: in front, the others pause, the speaker switches to us at once.
    fn intent(&mut self, now: Instant, src: &str) {
        let who = player::from_source(src);
        if who == player::RADIO {
            self.wanted = None;
        }
        if self.owner.as_deref().is_some_and(|o| o != src) {
            self.owner = None;
        }
        self.all(format!("yield {src}"));
        if self.front != (who, player::PLAYING) {
            self.set_front((who, player::PAUSED));
        }
        self.want(now, self.way_of(who));
    }

    /// One speaker, several sources: the newest playing owns it (zd1-linkd's rules).
    fn state(&mut self, now: Instant, st: &str, src: &str) {
        let who = player::from_source(src);
        match st {
            "playing" => {
                if self.owner.as_deref() != Some(src) {
                    self.all(format!("yield {src}"));
                    self.owner = Some(src.to_string());
                }
                self.set_front((who, player::PLAYING));
                self.want(now, self.way_of(who));
            }
            "paused" | "stopped" => {
                // stopped with its sender still connected: paused, as a person sees it
                let kept = self.senders.iter().any(|s| s.1 == who);
                match self.owner.as_deref() {
                    Some(o) if o != src => return,
                    Some(_) => {
                        self.owner = None;
                        self.all(format!("resume {src}"));
                    }
                    None => {}
                }
                if self.front.0 != player::NONE && self.front.0 != who {
                    return;
                }
                self.set_front(if st == "paused" || kept {
                    (who, player::PAUSED)
                } else {
                    (player::NONE, player::STOPPED)
                });
            }
            _ => self.log(format!("unknown state: {st}")),
        }
    }

    // ---- host link requests ----

    fn host(&mut self, now: Instant, client: u64, arg: &str) {
        let Some((seq, m)) = arg.split_once(' ').and_then(|(s, h)| Some((s.parse().ok()?, zd1_text::unhex(h)?))) else {
            return self.log("host: SEQ HEX");
        };
        match codec::decode(&m).map(|d| d.name() == "Unlock") {
            Err(e) => self.reply(client, seq, &codec::error_reply(HostErr::Malformed, &e.to_string())),
            Ok(false) => self.out.push(Out::Host(client, seq, m)),
            Ok(true) if self.confirm.is_some() => {
                self.reply(client, seq, &codec::error_reply(HostErr::Busy, "another confirmation is waiting"));
            }
            Ok(true) => {
                self.confirm = Some(Confirm { client, seq, until: now + CONFIRM });
                self.log("a pairing asks: play/pause on the speaker within 30 s allows it");
                if self.session == Session::Off {
                    self.want(now, Way::AirPlay); // the PIC sends that key only while we have the speaker
                }
            }
        }
    }

    fn confirmed(&mut self, ok: bool) {
        let Some(c) = self.confirm.take() else { return };
        self.log(if ok { "pairing allowed at the speaker" } else { "pairing: nobody allowed it" });
        let r = match codec::encode_msg(&msg::Ok) {
            Ok(r) if ok => r,
            _ => codec::error_reply(HostErr::Denied, "nobody pressed play/pause at the speaker"),
        };
        self.reply(c.client, c.seq, &r);
    }

    pub fn reply(&mut self, client: u64, seq: u16, reply: &[u8]) {
        self.out.push(Out::To(client, format!("host {seq} {}", zd1_text::hex(reply))));
    }
}

/// A line of the display, not a command.
fn is_line(m: &[u8]) -> bool {
    m.get(2).is_some_and(|&c| c == Line::Title as u8 || c == Line::Artist as u8)
}
