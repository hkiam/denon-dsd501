//! btd, the output, the speaker and /run/denon-bt.

use crate::clock::{Clock, bend};
use crate::state::{Said, State};
use std::io::{BufRead, BufReader, Read, Write};
use std::os::unix::net::{UnixListener, UnixStream};
use std::path::Path;
use std::process::{ChildStdin, Command, Stdio};
use std::sync::{Arc, Mutex};
use std::time::{Duration, Instant};
use zd1_audio::{Args, Output, Speaker, Stream, speaker::Event};

const SOURCE: &str = "bluetooth"; // our name to denon-linkd
const SOCKET: &str = "/run/denon-bt";
const USAGE: &str = "denon-bt [--name NAME] [--device hw:0,0] [--hci /dev/bthci0] [--dir /data/zd1/bluetooth] \
                     [--btd btd] [--usb VENDOR:PRODUCT] [-v]";
/// denon-linkd forgets the adapter after 30 s.
const SAY_ADAPTER: u32 = 10;

/// btd's stdin while it runs.
#[derive(Clone, Default)]
struct Btd(Arc<Mutex<Option<ChildStdin>>>);

impl Btd {
    fn send(&self, line: &str) {
        if let Some(w) = self.0.lock().unwrap().as_mut() {
            tracing::debug!(line, "-> btd");
            let _ = w.write_all(format!("{line}\n").as_bytes()); // gone: its stdout says so
        }
    }
}

pub fn main() {
    zd1_compat::init();
    let args = Args::parse(USAGE, &["--name", "--device", "--hci", "--dir", "--btd", "--usb"], &["-v"]);
    args.log();
    let dir = args.get("--dir").unwrap_or("/data/zd1/bluetooth").to_string();
    if let Err(e) = std::fs::create_dir_all(&dir) {
        tracing::warn!(dir, %e, "phones will have to pair again after a restart");
    }
    let (btd, state) = (Btd::default(), Arc::new(Mutex::new(State::default())));
    let b = btd.clone();
    let speaker = Speaker::start(SOURCE, move |ev| match ev {
        Event::Key { key, .. } => b.send(key),
        Event::Yield { .. } | Event::Release { .. } => b.send("pause"),
        Event::Volume(_) => {} // the next look has it
    });
    let out = Output::start(args.device(), speaker.clone());
    commands(btd.clone(), state.clone());
    let had = format!("{dir}/adapter");
    look(btd.clone(), state.clone(), speaker.clone(), had.clone());

    let hci = args.get("--hci").unwrap_or("/dev/bthci0");
    let mut call = vec!["--hci".into(), hci.into(), "--store".into(), format!("{dir}/phones")];
    call.extend(["--name".into(), args.name()]);
    if let Some(usb) = args.get("--usb") {
        call.extend(["--usb".into(), usb.into()]);
    }
    tracing::info!(hci, "waiting for a Bluetooth adapter");
    loop {
        if Path::new(hci).exists() || hci.contains(':') {
            let t = Instant::now();
            run(args.get("--btd").unwrap_or("btd"), &call, &btd, &state, &speaker, &out, &had);
            // one that fails at once isn't started every second
            if t.elapsed() < Duration::from_secs(5) {
                std::thread::sleep(Duration::from_secs(5));
            }
        }
        std::thread::sleep(Duration::from_secs(1));
    }
}

/// One life of btd: until the adapter is gone.
fn run(program: &str, call: &[String], btd: &Btd, state: &Mutex<State>, speaker: &Speaker, out: &Output, had: &str) {
    let mut child = match Command::new(program).args(call).stdin(Stdio::piped()).stdout(Stdio::piped()).spawn() {
        Ok(c) => c,
        Err(e) => return tracing::error!(program, %e, "doesn't start"),
    };
    *btd.0.lock().unwrap() = child.stdin.take();
    let mut from = BufReader::new(child.stdout.take().unwrap());
    let mut stream: Option<(Stream, Clock)> = None;
    let (mut head, mut data, mut samples) = ([0u8; 3], Vec::new(), Vec::new());
    while from.read_exact(&mut head).is_ok() {
        data.resize(u16::from_le_bytes([head[1], head[2]]) as usize, 0);
        if from.read_exact(&mut data).is_err() {
            break;
        }
        if head[0] == b'P' {
            let Some((s, clock)) = stream.as_mut() else { continue };
            if speaker.yielded() {
                continue; // the phone is asked to pause; what it still sends isn't kept for later
            }
            samples.clear();
            samples.extend(data.as_chunks::<2>().0.iter().map(|b| i16::from_le_bytes(*b)));
            let by = clock.packet(samples.len() / 2, out.queued());
            if by == 0 {
                out.push(*s, &samples, None)
            } else {
                out.push(*s, &bend(&samples, by), None)
            }
            continue;
        }
        let line = String::from_utf8_lossy(&data);
        tracing::debug!(%line, "btd");
        let mut st = state.lock().unwrap();
        match st.said(&line) {
            Said::Ready => {
                tracing::info!(%line, "the adapter runs");
                if !Path::new(had).exists() {
                    let _ = std::fs::write(had, "");
                }
                st.tick(Instant::now(), speaker.level()).iter().for_each(|l| btd.send(l));
            }
            Said::Peer(on) => {
                tracing::info!(on, "a phone");
                if !on && let Some((s, _)) = stream.take() {
                    out.flush(s);
                    out.stop();
                }
                speaker.session(on);
            }
            Said::Stream(rate) => {
                tracing::info!(rate, "the phone plays");
                // a person pressed play there, whoever has the speaker
                if speaker.yielded() || !speaker.audio_on() {
                    speaker.intent();
                }
                stream = Some((out.start_stream(rate, 2, 16), Clock::new(rate)));
            }
            Said::Stop => {
                if let Some((s, _)) = stream.take() {
                    out.flush(s);
                }
            }
            Said::Volume(v) => speaker.send(&format!("volume {v}")),
            Said::Track => speaker.track(&st.title, &st.artist),
            Said::Nothing => {}
        }
    }
    *btd.0.lock().unwrap() = None;
    let how = child.wait();
    tracing::info!(?how, "the adapter is gone");
    out.stop();
    speaker.session(false);
    state.lock().unwrap().gone();
}

/// Once a second: pairing's end, the volume for the phone, and denon-linkd hears of the adapter.
fn look(btd: Btd, state: Arc<Mutex<State>>, speaker: Speaker, had: String) {
    std::thread::spawn(move || {
        for n in (0..SAY_ADAPTER).cycle() {
            let lines = state.lock().unwrap().tick(Instant::now(), speaker.level());
            lines.iter().for_each(|l| btd.send(l));
            if n == 0 && Path::new(&had).exists() {
                speaker.send("adapter");
            }
            std::thread::sleep(Duration::from_secs(1));
        }
    });
}

/// /run/denon-bt.
fn commands(btd: Btd, state: Arc<Mutex<State>>) {
    let _ = std::fs::remove_file(SOCKET);
    let socket = match UnixListener::bind(SOCKET) {
        Ok(s) => s,
        Err(e) => return tracing::error!(%e, SOCKET),
    };
    std::thread::spawn(move || {
        for s in socket.incoming().flatten() {
            let _ = answer(s, &btd, &state);
        }
    });
}

fn answer(mut s: UnixStream, btd: &Btd, state: &Mutex<State>) -> std::io::Result<()> {
    s.set_read_timeout(Some(Duration::from_secs(2)))?;
    s.set_write_timeout(Some(Duration::from_secs(2)))?;
    let mut line = String::new();
    BufReader::new(&s).take(200).read_line(&mut line)?;
    let mut st = state.lock().unwrap();
    let reply = match st.command(line.trim(), Instant::now()) {
        Err(e) => format!("error {e}"),
        Ok(l) => {
            if let Some(l) = l {
                btd.send(&l);
            }
            st.status.to_string()
        }
    };
    drop(st);
    writeln!(s, "{reply}")
}
