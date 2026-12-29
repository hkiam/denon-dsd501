//! Whether the system in a slot does its work (the Denon; init runs `zd1-slot confirm` in every one it starts): the
//! PIC has taken our ready, the page answers and lets somebody log in over SSH; on trial also: it is on the network, or
//! nobody could reach it to put it right. All that for HOLD in a row makes it the good one. A trial that isn't
//! there after LONGEST is ended: a restart, and the one before it runs again.

use crate::plan::Plan;
use crate::{Slot, boot};
use std::io::{Read, Write};
use std::net::{Ipv4Addr, SocketAddr, TcpStream};
use std::time::{Duration, Instant};

const HOLD: Duration = Duration::from_secs(15);
const LONGEST: Duration = Duration::from_secs(240);

/// What the service at `port` says to `ask`, its beginning.
fn answers(port: u16, ask: &[u8], with: &[u8]) -> bool {
    let to = SocketAddr::from((Ipv4Addr::LOCALHOST, port));
    let ask = || -> std::io::Result<bool> {
        let mut s = TcpStream::connect_timeout(&to, Duration::from_secs(2))?;
        s.set_read_timeout(Some(Duration::from_secs(4)))?;
        s.write_all(ask)?;
        let mut got = vec![0; with.len()];
        s.read_exact(&mut got)?;
        Ok(got == with)
    };
    ask().unwrap_or(false)
}

/// An address somebody gave us, on any interface: not 127.0.0.1, not the 169.254 one of our own.
fn on_the_network() -> bool {
    let mut list: *mut libc::ifaddrs = std::ptr::null_mut();
    if unsafe { libc::getifaddrs(&mut list) } != 0 {
        return false;
    }
    let (mut at, mut found) = (list, false);
    while let Some(i) = unsafe { at.as_ref() } {
        if let Some(a) = unsafe { i.ifa_addr.as_ref() }
            && i32::from(a.sa_family) == libc::AF_INET
        {
            let a = unsafe { &*i.ifa_addr.cast::<libc::sockaddr_in>() };
            let ip = Ipv4Addr::from(u32::from_be(a.sin_addr.s_addr));
            found |= !(ip.is_loopback() || ip.is_link_local() || ip.is_unspecified());
        }
        at = i.ifa_next;
    }
    unsafe { libc::freeifaddrs(list) };
    found
}

/// The first thing missing, None: it does its work.
fn missing(trial: bool) -> Option<&'static str> {
    if !std::path::Path::new("/run/denon-pic-ready").exists() {
        return Some("display");
    }
    if !answers(80, b"GET /api/hello HTTP/1.1\r\nHost: 127.0.0.1\r\n\r\n", b"HTTP/1.1 200") {
        return Some("web");
    }
    if !answers(22, b"", b"SSH-") {
        return Some("ssh");
    }
    (trial && !on_the_network()).then_some("network")
}

pub fn run() -> Result<String, String> {
    let Some(s) = boot().running else { return Ok("not from a slot: nothing to confirm".into()) };
    let trial = Plan::load().trial == Some(s);
    let start = Instant::now();
    let mut since = None;
    loop {
        match missing(trial) {
            None => {
                if since.get_or_insert_with(Instant::now).elapsed() >= HOLD {
                    return good(s);
                }
            }
            Some(what) => {
                since = None;
                if trial && start.elapsed() > LONGEST {
                    let mut p = Plan::load();
                    p.broken(s, what);
                    p.save()?;
                    unsafe { libc::kill(1, libc::SIGTERM) };
                    return Err(format!(
                        "slot {}: no {what} in {} s: back to the one before",
                        s.name(),
                        LONGEST.as_secs()
                    ));
                }
            }
        }
        std::thread::sleep(Duration::from_secs(3));
    }
}

fn good(s: Slot) -> Result<String, String> {
    let mut p = Plan::load(); // the page may have changed it
    p.confirm(s);
    p.save()?;
    let _ = std::fs::write("/run/zd1/good", s.name());
    Ok(format!("slot {} does its work: the good one", s.name()))
}
