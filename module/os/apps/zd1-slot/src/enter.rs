//! From the rescue into a slot, by init before it does anything else: the slot becomes the root, the rescue's files
//! are taken out of RAM (some 10 MB), the slot's init goes on as process 1. Up to the point where they are deleted
//! every fault is an Err and the rescue goes on; after it, a restart, and the plan knows what to think of it.

use crate::plan::Plan;
use crate::{Slot, holds_system, mount, mtd, package};
use std::fs;
use std::os::unix::fs::MetadataExt;
use std::path::Path;
use zd1_sys::{cstr, umount};

/// What the slot's init takes for the kernel's command line, in its environment.
pub const CMDLINE: &str = "ZD1_CMDLINE";
const AT: &str = "/mnt";

/// The slot the plan has for now, entered: this doesn't return then. /data is mounted, for reading and writing.
/// `say`: a line on the kernel log.
pub fn choose(cmdline: &str, say: &dyn Fn(&str)) {
    let word = |k: &str| cmdline.split_whitespace().find_map(|w| w.strip_prefix(k)).unwrap_or_default();
    let mut plan = Plan::load();
    // twice: an update that can't be entered, then the good one
    for _ in 0..2 {
        let before = plan.clone();
        let next = plan.decide(word("zd1.image="), |s| crate::stamp(s).is_some());
        if plan != before
            && let Err(e) = plan.save()
        {
            // a system we can't count the starts of could hold the speaker for ever
            return say(&format!("slots: {e}: the rescue"));
        }
        let Some(s) = next else {
            return say(&match plan.failed.as_str() {
                "" => "slots: the system in the app partition".to_string(),
                why => format!("slots: the rescue ({why})"),
            });
        };
        let trial = plan.trial == Some(s);
        say(&format!("slots: starting slot {}{}", s.name(), if trial { ", on trial" } else { "" }));
        let good = plan.good.unwrap_or(s);
        let e = enter(s, &slot_cmdline(cmdline, s, good), say);
        say(&format!("slots: slot {}: {e}", s.name()));
        plan.broken(s, "unreadable");
        if let Err(e) = plan.save() {
            return say(&format!("slots: {e}"));
        }
        if !trial {
            return;
        }
    }
}

/// The command line as the boot stub of a speaker whose MCU knows slots would have made it.
fn slot_cmdline(cmdline: &str, s: Slot, good: Slot) -> String {
    let rest: Vec<&str> =
        cmdline.split_whitespace().filter(|w| *w != "zd1.rescue" && !w.starts_with("zd1.system=")).collect();
    format!("{} zd1.slot={} zd1.good={}", rest.join(" "), s.name(), good.name())
}

fn enter(s: Slot, cmdline: &str, say: &dyn Fn(&str)) -> String {
    let Some(n) = mtd(s.partition()) else { return format!("no partition {}", s.partition()) };
    // only a root in RAM may be deleted
    let mut fs_: libc::statfs = unsafe { std::mem::zeroed() };
    const IN_RAM: [u32; 2] = [0x8584_58f6, 0x0102_1994]; // ramfs, tmpfs
    if unsafe { libc::statfs(c"/".as_ptr(), &mut fs_) } != 0 || !IN_RAM.contains(&(fs_.f_type as u32)) {
        return "the root isn't in RAM".into();
    }
    if let Err(e) = mount(&format!("/dev/mtdblock{n}"), AT, true) {
        return e;
    }
    let wrong = if holds_system(AT).is_none() {
        Some("no system")
    } else if package::kernel(AT) != package::kernel("") {
        Some("for another kernel")
    } else {
        None
    };
    if let Some(e) = wrong {
        umount(AT);
        return e.into();
    }
    let to = format!("{AT}/data");
    if let Err(e) = zd1_sys::mount("/data", &to, "", libc::MS_MOVE, "") {
        umount(AT);
        return format!("/data: {e}");
    }
    let e = go(cmdline);
    // half gone: only a restart helps. It counts as one that didn't get there
    say(&format!("slots: {e}: restarting"));
    unsafe {
        libc::sync();
        libc::reboot(libc::RB_AUTOBOOT);
    }
    e
}

/// The point of no return.
fn go(cmdline: &str) -> String {
    use std::os::unix::process::CommandExt;
    for d in ["/dev/pts", "/var", "/tmp", "/run", "/sys", "/proc", "/dev"] {
        unsafe { libc::umount2(cstr(d).as_ptr(), libc::MNT_DETACH) };
    }
    if let Ok(root) = fs::metadata("/") {
        clear(Path::new("/"), root.dev());
    }
    let step = |r: libc::c_int| if r == 0 { Ok(()) } else { Err(std::io::Error::last_os_error()) };
    let moved = (|| {
        std::env::set_current_dir(AT)?;
        step(unsafe { libc::mount(c".".as_ptr(), c"/".as_ptr(), std::ptr::null(), libc::MS_MOVE, std::ptr::null()) })?;
        step(unsafe { libc::chroot(c".".as_ptr()) })?;
        std::env::set_current_dir("/")
    })();
    if let Err(e) = moved {
        return format!("the new root: {e}");
    }
    let mut init = std::process::Command::new("/sbin/init");
    if let Ok(c) = fs::File::options().read(true).write(true).open("/dev/console")
        && let (Ok(a), Ok(b)) = (c.try_clone(), c.try_clone())
    {
        init.stdin(a).stdout(b).stderr(c);
    }
    format!("/sbin/init: {}", init.env(CMDLINE, cmdline).exec())
}

/// Everything below `dir` on file system `dev` deleted: what is mounted there stays.
fn clear(dir: &Path, dev: u64) {
    let Ok(entries) = fs::read_dir(dir) else { return };
    for e in entries.flatten() {
        let p = e.path();
        match fs::symlink_metadata(&p) {
            Ok(m) if m.dev() != dev => {}
            Ok(m) if m.is_dir() => {
                clear(&p, dev);
                let _ = fs::remove_dir(&p);
            }
            _ => {
                let _ = fs::remove_file(&p);
            }
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn the_command_line_of_a_slot() {
        let c = "console=ttyS1 zd1.boot=b zd1.image=i zd1.system=s:1 zd1.rescue";
        assert_eq!(slot_cmdline(c, Slot::B, Slot::A), "console=ttyS1 zd1.boot=b zd1.image=i zd1.slot=b zd1.good=a");
    }

    #[test]
    fn clearing_stays_on_the_file_system() {
        let d = std::env::temp_dir().join(format!("zd1-clear-{}", std::process::id()));
        fs::create_dir_all(d.join("a/b")).unwrap();
        fs::write(d.join("a/b/f"), "x").unwrap();
        std::os::unix::fs::symlink("/", d.join("a/root")).unwrap();
        let dev = fs::metadata(&d).unwrap().dev();
        clear(&d, dev + 1);
        assert!(d.join("a/b/f").exists());
        clear(&d, dev);
        assert_eq!(fs::read_dir(&d).unwrap().count(), 0, "and the link's target is still there");
        assert!(Path::new("/tmp").exists());
        fs::remove_dir(&d).unwrap();
    }
}
