//! The Denon's update file: one line of text, then the system.cpio.gz (module/os/assemble.py writes it):
//!
//!   DSD501-SYSTEM 1 VERSION KERNEL LENGTH SHA256
//!
//! VERSION, LENGTH and SHA256 are the system's; KERNEL names the kernel its modules are for (/usr/lib/zd1/kernel),
//! which an update doesn't bring. Checked for damage, not signed: whoever may send it one has the speaker's password.

use crate::plan::Plan;
use crate::{Slot, boot, install, update_lock};
use sha2::{Digest, Sha256};
use std::io::Read;

/// The largest system taken (a slot has 32 MB, unpacked).
pub const LARGEST: u64 = 16 << 20;
const KERNEL: &str = "/usr/lib/zd1/kernel";

/// Why an update wasn't installed: a word for the page, the details for the log.
#[derive(Debug, PartialEq, Eq)]
pub struct Refused(pub &'static str, pub String);

fn no<T>(what: &'static str, why: impl Into<String>) -> Result<T, Refused> {
    Err(Refused(what, why.into()))
}

#[derive(Debug, PartialEq, Eq)]
pub struct Head {
    pub version: String,
    pub kernel: String,
    pub length: u64,
    pub sha256: String,
}

impl Head {
    pub fn read(r: &mut impl Read) -> Result<Head, Refused> {
        let (mut line, mut b) = (Vec::new(), [0u8]);
        loop {
            match r.read_exact(&mut b) {
                Ok(()) if b[0] == b'\n' => break,
                Ok(()) if line.len() < 200 => line.push(b[0]),
                _ => return no("file", "no first line"),
            }
        }
        let line = String::from_utf8(line).unwrap_or_default();
        let f: Vec<&str> = line.split(' ').collect();
        let ["DSD501-SYSTEM", format, version, kernel, length, sha256] = f[..] else {
            return no("file", "another kind of file");
        };
        if format != "1" {
            return no("format", format!("format {format}"));
        }
        let word = |s: &str| !s.is_empty() && s.len() <= 40 && s.bytes().all(|b| b.is_ascii_graphic() && b != b'=');
        let length = length.parse().unwrap_or(0);
        if !word(version) || !word(kernel) || length == 0 || length > LARGEST || sha256.len() != 64 {
            return no("file", format!("a first line that makes no sense: {line}"));
        }
        Ok(Head { version: version.into(), kernel: kernel.into(), length, sha256: sha256.into() })
    }

    /// The slot's stamp, as any other update's: "VERSION SHA LENGTH".
    pub fn stamp(&self) -> String {
        format!("{} {} {}", self.version, &self.sha256[..12], self.length)
    }
}

/// The system read through its checksum.
struct Checked<R> {
    from: R,
    hash: Sha256,
}

impl<R: Read> Read for Checked<R> {
    fn read(&mut self, b: &mut [u8]) -> std::io::Result<usize> {
        let n = self.from.read(b)?;
        self.hash.update(&b[..n]);
        Ok(n)
    }
}

/// What a slot's or our own system says of the kernel it is for.
pub(crate) fn kernel(root: &str) -> String {
    std::fs::read_to_string(format!("{root}{KERNEL}")).unwrap_or_default().trim().to_string()
}

/// An update file into the slot that isn't in use, to be started once at the next restart. Its version and slot.
/// `begin`: it looks right, the slot is about to be erased.
pub fn update(r: &mut impl Read, begin: impl FnOnce()) -> Result<(String, Slot), Refused> {
    let Ok(_one) = update_lock() else { return no("busy", "another update runs") };
    let head = Head::read(r)?;
    let ours = kernel("");
    if head.kernel != ours {
        return no("kernel", format!("for kernel {}, this is {ours}", head.kernel));
    }
    // settings in RAM forget the plan at the restart, and the update would never start
    if !std::path::Path::new("/data/.zd1-data").exists() {
        return no("storage", "/data isn't on the flash");
    }
    let mut plan = Plan::load();
    let running = boot().running;
    if running.is_some() && plan.trial == running {
        return no("trial", "what runs is itself on trial: the other slot is the way back");
    }
    let slot = plan.target(running);
    if plan.next.take().is_some() {
        plan.save().or_else(|e| no("storage", e))?;
    }
    begin();
    let mut from = Checked { from: r.take(head.length), hash: Sha256::new() };
    let done = install(slot, &head.stamp(), &mut from, &mut |f| {
        std::io::copy(f, &mut std::io::sink()).map_err(|e| e.to_string())?;
        let got: String = f.hash.finalize_reset().iter().map(|b| format!("{b:02x}")).collect();
        if got == head.sha256 { Ok(()) } else { Err("the checksum is wrong".into()) }
    });
    match done {
        Ok(m) => println!("{m}"),
        // cut short or damaged, or the flash: the same for whoever sent it, the log tells them apart
        Err(e) => return no("damaged", e),
    }
    (plan.next, plan.trial, plan.rescue, plan.failed) = (Some(slot), None, false, String::new());
    plan.save().or_else(|e| no("storage", e))?;
    Ok((head.version, slot))
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn the_first_line() {
        let sha = "ab".repeat(32);
        let good = format!("DSD501-SYSTEM 1 68db33c denon-0123 5000000 {sha}\n\x1f+");
        let mut r = good.as_bytes();
        let h = Head::read(&mut r).unwrap();
        assert_eq!((h.version.as_str(), h.kernel.as_str(), h.length), ("68db33c", "denon-0123", 5_000_000));
        assert_eq!(h.stamp(), "68db33c abababababab 5000000");
        assert_eq!(r, b"\x1f+", "not a byte more");
        let why = |s: &str| Head::read(&mut s.as_bytes()).unwrap_err().0;
        assert_eq!(why(""), "file");
        assert_eq!(why(&"x".repeat(5000)), "file");
        assert_eq!(why("PK\x03\x04 zip\n"), "file");
        assert_eq!(why(&good.replace(" 1 ", " 2 ")), "format");
        assert_eq!(why(&good.replace("5000000", "99000000")), "file");
        assert_eq!(why(&good.replace("5000000", "-1")), "file");
        assert_eq!(why(&good.replace(&sha, "ab")), "file");
    }
}
