//! The I/O around `core`: the SPI slave through /dev/mem, the receivers' socket, the settings and records.

use crate::buttons::Button;
use crate::cne::{self, Cne};
use crate::core::{Core, Out};
use crate::stock::{Net, reg};
use crate::wps::{self, Outcome};
use dm870::DevMem;
use dm870::gpio::{Level, Pin, gpio};
use dm870::pads::{self, pads};
use dm870::timers::timers;
use std::io::{ErrorKind, Read, Write};
use std::os::unix::net::{UnixListener, UnixStream};
use std::sync::atomic::{AtomicBool, Ordering};
use std::sync::{Arc, Mutex, mpsc};
use std::time::{Duration, Instant, SystemTime};
use zd1_hostlink::codec::{self, Val};
use zd1_hostlink::{Err as HostErr, NetMode, Record};
use zd1_link::Link;
use zd1_link::spi::spec::status;
use zd1_linkd::records::{self, Servers, Wifi};
use zd1_net::wpa::Wpa;

const SOCKET: &str = "/run/zd1link";
/// denon-bt's command socket (module/os/apps/denon-bt): the NetLink key sends `pairing on` here.
const BLUETOOTH: &str = "/run/denon-bt";
/// There once the PIC has taken our ready, until the next boot. A second ready makes it start over (amplifiers, DSP, its
/// 30 reads) [PIC 501app link_dispatch, reg 0x11]: not after a mere restart of this program.
const GREETED: &str = "/run/denon-pic-ready";
/// Our version in the speaker's menu: 13 characters; nothing checks it.
const VERSION: &[u8] = b"zd1-os denon\0";

struct Client {
    s: UnixStream,
    buf: Vec<u8>,
    id: u64,
    /// it asked for the State record whenever it changes (`subscribe state`: zd1-netd)
    state: bool,
}

struct App {
    link: Link<DevMem>,
    core: Core,
    clients: Vec<Client>,
    next_id: u64,
    ident: String,
    boot: String,
    /// the slot that runs, the good one
    slots: (Option<zd1_slot::Slot>, Option<zd1_slot::Slot>),
    net: records::Net,
    wifi: Arc<Mutex<Wifi>>,
    servers: Arc<Mutex<Servers>>,
    stamps: Arc<Mutex<[String; 2]>>,
    /// the State record as the subscribers last got it
    state_sent: Vec<u8>,
    /// a record a network client reads in pieces: (client, record, its bytes)
    pieces: Vec<(u64, u8, Vec<u8>)>,
    /// WPS under way: how it went comes here, and its end is asked for there
    wps: Option<(mpsc::Receiver<Outcome>, Arc<AtomicBool>)>,
}

fn say(s: &str) {
    println!("[denon-linkd] {s}");
}

fn sync() {
    unsafe { libc::sync() };
}

pub fn main() {
    let mut mem = match DevMem::open() {
        Ok(m) => m,
        Err(e) => {
            eprintln!("denon-linkd: /dev/mem: {e}");
            std::process::exit(1);
        }
    };
    if !pads(&mut mem).holds(&pads::BL2) {
        eprintln!("denon-linkd: the pads aren't routed (init's zd1-board up didn't run): the PIC won't hear us");
    }
    let _ = std::fs::create_dir_all("/run");
    let _ = std::fs::remove_file(SOCKET);
    let listener = UnixListener::bind(SOCKET).and_then(|l| {
        l.set_nonblocking(true)?;
        Ok(l)
    });
    if let Err(e) = &listener {
        eprintln!("denon-linkd: {SOCKET}: {e}");
    }
    let boot = zd1_slot::boot();
    let mut app = App {
        link: Link::new(mem),
        core: Core::new(Cne::parse(&std::fs::read_to_string(cne::FILE).unwrap_or_default())),
        clients: Vec::new(),
        next_id: 0,
        ident: records::os_ident(),
        boot: boot.image,
        slots: (boot.running, boot.good),
        net: records::Net::default(),
        wifi: records::watch_wifi(),
        servers: Arc::default(),
        stamps: records::watch_stamps(),
        state_sent: Vec::new(),
        pieces: Vec::new(),
        wps: None,
    };
    app.link.set_plain_host(true);
    app.link.set_value(reg::VERSION, VERSION);
    app.link.set_value(reg::BOOT_VERSION, b"-\0");
    app.link.set_status(status::READY);
    if std::path::Path::new(GREETED).exists() {
        app.link.assume_status_taken();
        app.core.greeted();
        say("started again: the PIC has our ready already");
    }
    let mut clock = Clock::default();
    clock.keep(app.core.needs_clock());
    let mut settings = None;
    app.second(&mut settings);
    say(&format!("up as {} for the stock PIC", app.ident));

    // The PIC clocks on whether we are there or not: put aside for a time slice, we would lose what it sends (the RX FIFO
    // holds 64 bytes, its 30 reads are 800) and leave holes in what it reads. The loop below never keeps the CPU for long.
    // By hand: musl's sched_setscheduler only says ENOSYS. After the threads above, which keep the normal one.
    let mut first: libc::sched_param = unsafe { std::mem::zeroed() };
    first.sched_priority = 10;
    if unsafe { libc::syscall(libc::SYS_sched_setscheduler, 0, libc::SCHED_FIFO, &raw const first) } != 0 {
        say(&format!("no real-time priority: {}", std::io::Error::last_os_error()));
    }

    let mut last_activity = timers(app.link.mmio()).now();
    let mut last_second = Instant::now();
    let (mut netlink, mut wps) = (Button::default(), Button::default());
    let (mut waits_since, mut last_nap) = (Instant::now(), Instant::now());
    loop {
        let before = app.link.activity();
        let had = app.link.status_taken();
        app.link.poll();
        if app.link.status_taken() && !had {
            app.core.ready_taken(Instant::now());
            app.link.forget(reg::CONFIG);
            let _ = std::fs::write(GREETED, "");
        }
        if app.link.activity() != before {
            app.core.pic_talks(Instant::now());
        }
        while let Some(e) = app.link.next_event() {
            if e.reg == reg::READY_ACK {
                app.link.forget(reg::CONFIG); // an answer from before it started over
            }
            app.core.pic(Instant::now(), &e);
        }
        if let Ok(l) = &listener {
            app.accept(l);
        }
        app.read_clients();
        if netlink.pressed(Instant::now(), gpio(app.link.mmio()).level(Pin::X17P17) == Level::Low) {
            app.core.netlink(Instant::now());
        }
        if wps.pressed(Instant::now(), gpio(app.link.mmio()).level(Pin::SrSpiMiso) == Level::Low) {
            app.core.wps(Instant::now());
        }
        if let Some((r, _)) = &app.wps
            && let Some(o) = match r.try_recv() {
                Ok(o) => Some(o),
                Err(mpsc::TryRecvError::Empty) => None,
                Err(mpsc::TryRecvError::Disconnected) => Some(Outcome::Failed),
            }
        {
            app.wps = None;
            app.core.wps_done(o);
        }
        app.core.tick(Instant::now());
        if last_second.elapsed() >= Duration::from_secs(1) && !app.core.reading() {
            last_second = Instant::now();
            app.second(&mut settings);
        }
        app.obey();
        clock.keep(app.core.needs_clock());
        if app.link.status_taken()
            && app.link.queued() == 0
            && let Some((r, data)) = app.core.next_message(Instant::now())
        {
            app.link.notify(r, &data);
        }
        if app.link.activity() != before {
            last_activity = timers(app.link.mmio()).now();
        }
        let quiet = timers(app.link.mmio()).us_since(last_activity);
        if app.link.rx_busy() && quiet > 100_000 {
            app.link.drop_partial();
            say("a request half received, then nothing for 100 ms: dropped (bytes lost?)");
        }
        // mid-transfer, or the PIC's 30 configuration writes on their way: keep the bytes flowing
        let reading = app.core.reading();
        if !reading {
            waits_since = Instant::now();
        }
        // The PIC is at its DSP for 6-8 s; without the DSP's clock for ever, and nobody else would get to run, not even
        // the console [HW 2026-12-28]. A read lost in such a nap is made good (`Core::tick`).
        let nap = waits_since.elapsed() > PATIENCE && last_nap.elapsed() > NAP_EVERY && quiet > 3_000;
        if !nap && ((app.link.busy() && quiet < 20_000) || quiet < 3_000 || reading) {
            unsafe { libc::sched_yield() };
        } else {
            last_nap = Instant::now();
            std::thread::sleep(Duration::from_millis(1)); // one tick, or as long as the others need
        }
    }
}

/// How long we keep the CPU for the PIC's configuration reads, then how often we let go of it.
const PATIENCE: Duration = Duration::from_secs(12);
const NAP_EVERY: Duration = Duration::from_millis(30);

/// The audio output's clock while the PIC starts and nothing plays: silence ([`Core::needs_clock`]).
#[derive(Default)]
struct Clock(Option<std::process::Child>);

impl Clock {
    fn keep(&mut self, on: bool) {
        match (&mut self.0, on) {
            (None, true) => {
                use std::os::unix::process::CommandExt;
                let mut c = std::process::Command::new("aplay");
                c.args(["-q", "-D", "hw:0,0", "-t", "raw", "-f", "S16_LE", "-c", "2", "-r", "44100", "/dev/zero"]);
                c.stdin(std::process::Stdio::null());
                // not with this program's priority
                unsafe {
                    c.pre_exec(|| {
                        let normal: libc::sched_param = std::mem::zeroed();
                        libc::syscall(libc::SYS_sched_setscheduler, 0, libc::SCHED_OTHER, &raw const normal);
                        Ok(())
                    });
                }
                match c.spawn() {
                    Ok(c) => {
                        say("silence for the DSP's clock until the PIC is up");
                        self.0 = Some(c);
                    }
                    // said once: the PIC then waits until somebody plays
                    Err(e) => {
                        say(&format!("no silence for the DSP's clock: aplay: {e}"));
                        self.0 = std::process::Command::new("true").spawn().ok();
                    }
                }
            }
            (Some(c), false) => {
                // A receiver waits for the output. We don't wait for the driver to close it, 100 ms [HW 2026-12-28]: the
                // PIC is being answered.
                let _ = c.kill();
                if !matches!(c.try_wait(), Ok(None)) {
                    self.0 = None;
                }
            }
            _ => {}
        }
    }
}

impl App {
    /// What `core` wants done.
    fn obey(&mut self) {
        for o in self.core.take() {
            match o {
                Out::To(id, line) => {
                    if let Some(c) = self.clients.iter_mut().find(|c| c.id == id) {
                        let _ = writeln!(c.s, "{line}");
                    }
                }
                Out::Except(id, line) => {
                    let line = format!("{line}\n");
                    self.clients.retain_mut(|c| c.id == id || c.s.write_all(line.as_bytes()).is_ok());
                }
                Out::Log(s) => say(&s),
                Out::Save => {
                    let new = format!("{}.new", cne::FILE);
                    let r = std::fs::write(&new, self.core.cne.text()).and_then(|()| std::fs::rename(&new, cne::FILE));
                    if let Err(e) = r {
                        say(&format!("{}: {e}", cne::FILE));
                    }
                    sync();
                }
                Out::Name(name) => {
                    if let Err(e) = write_setting("name", &name) {
                        say(&format!("name from the speaker refused: {e}"));
                    }
                }
                Out::Host(id, seq, msg) => {
                    let r = self.host(id, &msg);
                    self.core.reply(id, seq, &r);
                    self.push_state();
                }
                Out::Bl2 => {
                    say("HCR 0x2120: rebooting into BL2");
                    sync();
                    self.link.reboot_to_bl2();
                }
                Out::Reset => {
                    if let Err(e) = write_setting("reset", "all") {
                        say(&format!("factory reset: {e}"));
                    }
                    sync();
                }
                Out::Restart => {
                    say("the PIC resets the module");
                    sync();
                    unsafe { libc::kill(1, libc::SIGTERM) }; // init stops the services and restarts
                }
                Out::Wps(true) => {
                    let (done, r) = mpsc::channel();
                    let stop = Arc::new(AtomicBool::new(false));
                    self.wps = Some((r, stop.clone()));
                    std::thread::spawn(move || {
                        normal_priority(); // the key alone takes this CPU a while
                        let _ = done.send(run_wps(&stop).unwrap_or_else(|e| {
                            say(&format!("WPS: {e}"));
                            Outcome::Failed
                        }));
                    });
                }
                Out::Wps(false) => {
                    if let Some((_, stop)) = &self.wps {
                        stop.store(true, Ordering::Relaxed);
                    }
                }
                Out::Bluetooth(line) => {
                    // denon-bt is its own process and may be absent or slow; this loop services the PIC's SPI in real time
                    // and must not block on connect/write. A short-lived thread does the best-effort send (a rare press).
                    std::thread::spawn(move || {
                        let r = UnixStream::connect(BLUETOOTH).and_then(|mut s| {
                            s.set_write_timeout(Some(Duration::from_secs(1)))?;
                            writeln!(s, "{line}")
                        });
                        match r {
                            Ok(()) => say(&format!("denon-bt: {line}")),
                            Err(e) => say(&format!("Bluetooth is off or the stick is unplugged ({line}): {e}")),
                        }
                    });
                }
            }
        }
    }

    /// Once a second: the network, the name, the clock, the State record.
    fn second(&mut self, settings: &mut Option<SystemTime>) {
        let now = Instant::now();
        let m = records::mtime(zd1_settings::FILE);
        let changed = m != *settings;
        let n = records::net_state();
        if n != self.net || changed || self.net == records::Net::default() {
            let ip = n.ip().to_string();
            let wired = !ip.is_empty() && ip == n.eth;
            let fixed = zd1_settings::address(&zd1_settings::load(), if wired { "eth" } else { "wifi" }).mode
                == NetMode::Static;
            self.link.set_value(reg::DHCP, if fixed { b"00" } else { b"10" });
            let file = format!("/sys/class/net/{}/address", if wired { "eth0" } else { "wlan0" });
            let mac = std::fs::read_to_string(file).unwrap_or_default().trim().to_uppercase();
            self.link.set_value(reg::MAC, &records::cstr(if mac.is_empty() { "-" } else { &mac }));
            self.core.net(Net { ip, wired, fixed });
            self.net = n;
        }
        if changed || settings.is_none() {
            *settings = m;
            self.core.name(now, &zd1_settings::get("name").unwrap_or_default());
        }
        let dns = std::fs::read_to_string(zd1_net::RESOLV_CONF).unwrap_or_default();
        let mut dns = dns.lines().filter_map(|l| l.strip_prefix("nameserver "));
        for r in reg::DNS {
            self.link.set_value(r, &records::cstr(dns.next().unwrap_or("-").trim()));
        }
        if let Ok(t) = SystemTime::now().duration_since(SystemTime::UNIX_EPOCH) {
            self.core.time(now, t.as_secs());
        }
        self.slots.1 = zd1_slot::boot().good; // the one that runs, once it is confirmed
        self.push_state();
    }

    fn state_record(&self) -> Vec<u8> {
        records::state(&records::Status {
            ident: &self.ident,
            slot: self.slots.0,
            good: self.slots.1,
            boot: &self.boot,
            mcu: "Denon stock PIC",
            net: &self.net,
            wifi: &self.wifi,
            stamps: &self.stamps,
            input: self.core.input(),
            volume: self.core.volume().unwrap_or(0),
            front: self.core.front(),
            senders: self.core.senders(),
        })
    }

    fn push_state(&mut self) {
        if !self.clients.iter().any(|c| c.state) {
            return;
        }
        let r = self.state_record();
        if r != self.state_sent {
            let line = format!("state {}\n", zd1_text::hex(&r));
            self.clients.retain_mut(|c| !c.state || c.s.write_all(line.as_bytes()).is_ok());
            self.state_sent = r;
        }
    }

    fn accept(&mut self, l: &UnixListener) {
        while let Ok((s, _)) = l.accept() {
            let _ = s.set_nonblocking(true);
            self.next_id += 1;
            let mut c = Client { s, buf: Vec::new(), id: self.next_id, state: false };
            let _ = c.s.write_all(self.core.hello().as_bytes()); // a one-shot `zd1-ctl CMD` may be gone already
            self.clients.push(c);
        }
    }

    fn read_clients(&mut self) {
        let (mut lines, mut gone) = (Vec::new(), Vec::new());
        let mut buf = [0u8; 512];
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
                    Err(e) if e.kind() == ErrorKind::Interrupted => {}
                    Err(_) => break false,
                }
            };
            if !keep {
                gone.push(c.id);
            }
            keep
        });
        for (id, l) in lines {
            if l == "subscribe state" {
                let r = self.state_record();
                if let Some(c) = self.clients.iter_mut().find(|c| c.id == id) {
                    c.state = true;
                    let _ = writeln!(c.s, "state {}", zd1_text::hex(&r));
                }
            } else if !l.is_empty() {
                self.core.line(Instant::now(), id, &l);
            }
        }
        for id in gone {
            self.pieces.retain(|p| p.0 != id);
            self.core.gone(id);
        }
    }

    /// The module's own host link requests, as zd1-linkd answers them. What our MCU firmware would answer: an error.
    fn host(&mut self, id: u64, msg: &[u8]) -> Vec<u8> {
        let m = match codec::decode(msg) {
            Ok(m) => m,
            Err(e) => return codec::error_reply(HostErr::Malformed, &e.to_string()),
        };
        let reply = match m.name() {
            "ModRecord" => {
                let (rec, off) = (m.n("record") as u8, m.n("offset") as usize);
                let kept = self.pieces.iter().find(|p| off > 0 && p.0 == id && p.1 == rec).map(|p| p.2.clone());
                let bytes = kept.unwrap_or_else(|| {
                    let b = self.record(rec);
                    self.pieces.retain(|p| p.0 != id);
                    self.pieces.push((id, rec, b.clone()));
                    b
                });
                let piece = &bytes[off.min(bytes.len())..(off + 240).min(bytes.len())];
                codec::encode("RecordReply", &[("total", Val::N(bytes.len() as u32)), ("data", Val::from(piece))])
            }
            "GetSetting" => codec::encode("SettingReply", &[("value", Val::from(records::setting_value(&m.s("key"))))]),
            "SetSetting" => {
                let key = m.s("key");
                let v = match write_setting(&key, &m.s("value")) {
                    Ok(()) => records::setting_value(&key),
                    Err(e) => format!("!{e}"),
                };
                codec::encode("SettingReply", &[("value", Val::from(v))])
            }
            name => return codec::error_reply(HostErr::Module, &format!("{name}: not with the stock PIC")),
        };
        reply.unwrap_or_else(|e| codec::error_reply(HostErr::Arg, &e.to_string()))
    }

    fn record(&self, n: u8) -> Vec<u8> {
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
}

/// This thread like everybody else's, not the link's.
fn normal_priority() {
    unsafe {
        let normal: libc::sched_param = std::mem::zeroed();
        libc::syscall(libc::SYS_sched_setscheduler, 0, libc::SCHED_OTHER, &raw const normal);
    }
}

/// WPS by push button with the Wi-Fi service's supplicant, up to its 2 min: the network that comes is kept, the
/// preferred one from now on, and the service starts again with it.
fn run_wps(stop: &AtomicBool) -> Result<Outcome, String> {
    const LONGEST: Duration = Duration::from_secs(130); // the supplicant says so itself after 120
    const GOODBYE: Duration = Duration::from_secs(3); // from the network to the end of the talk with the router
    let mut w = Wpa::open("wlan0").map_err(|e| format!("the Wi-Fi is off ({e})"))?;
    let ask = |w: &mut Wpa, c: &str| match w.request(c) {
        Ok(r) if r == "OK" => Ok(()),
        Ok(r) => Err(format!("{c}: {r}")),
        Err(e) => Err(format!("{c}: {e}")),
    };
    ask(&mut w, "SET wps_cred_processing 1")?; // to us, instead of joining by itself
    ask(&mut w, "WPS_PBC")?;
    let (mut until, mut network) = (Instant::now() + LONGEST, None);
    let end = loop {
        for e in w.events() {
            match wps::network(&e) {
                Some(Ok(n)) if network.is_none() => {
                    network = Some(n);
                    until = Instant::now() + GOODBYE;
                }
                Some(Err(why)) => say(&format!("WPS: a network we can't join: {why}")),
                _ => {}
            }
            if let Some(o) = wps::over(&e) {
                until = Instant::now();
                if o != Outcome::Joined && network.is_none() {
                    return Ok(o);
                }
            }
        }
        if Instant::now() >= until {
            break network;
        }
        if network.is_none() && stop.load(Ordering::Relaxed) {
            let _ = ask(&mut w, "WPS_CANCEL");
            return Ok(Outcome::Stopped);
        }
        std::thread::sleep(Duration::from_millis(200));
    };
    let Some(n) = end else {
        let _ = ask(&mut w, "WPS_CANCEL");
        return Ok(Outcome::Failed);
    };
    write_setting("wifi.add", &n)?;
    sync();
    Ok(Outcome::Joined)
}

/// Write a setting or do an action, applied at once.
fn write_setting(key: &str, value: &str) -> Result<(), String> {
    if zd1_settings::action(key).is_some() { zd1_settings::act(key, value) } else { zd1_settings::set(key, value) }?;
    say(&format!("setting {key} = {}", zd1_settings::shown(key, value)));
    zd1_settings::apply(key);
    Ok(())
}
