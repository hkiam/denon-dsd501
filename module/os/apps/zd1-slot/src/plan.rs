//! The Denon DSD-501 (feature `denon`): which system starts, decided by our own init. Its stock PIC knows no slots, so
//! the boot stub always starts the rescue, the system in the app partition; that one's init looks here first and goes
//! on into a slot (`enter`), or stays what it is. No I/O in this file but `load` and `save`.
//!
//!   - An update goes into the slot that isn't in use and is started on trial, once. Started again without having
//!     been confirmed, it failed: the good one again.
//!   - The good one is counted at every start and the count cleared once it is confirmed: after STARTS starts in a row
//!     that never got there, the rescue, once. That is also the way in by hand: the speaker's plug pulled and put back
//!     four times, before each start is through.
//!   - Another boot image (flashed over the serial console) than the slots were written under: it wins, whatever they
//!     hold.

use crate::Slot;

pub const FILE: &str = "/data/zd1/boot";
pub const STARTS: u32 = 3;

#[derive(Default, Clone, PartialEq, Eq, Debug)]
pub struct Plan {
    /// the boot image all this is about (`zd1.image=`)
    pub image: String,
    pub good: Option<Slot>,
    /// to be started once
    pub next: Option<Slot>,
    /// started once, not confirmed yet
    pub trial: Option<Slot>,
    /// how often the good one started since it was last confirmed
    pub starts: u32,
    /// the rescue next time, once
    pub rescue: bool,
    /// why the last attempt didn't work: "SLOT WHY", one word each; empty: it did
    pub failed: String,
}

impl Plan {
    pub fn parse(text: &str) -> Plan {
        let mut p = Plan::default();
        for (k, v) in text.lines().filter_map(|l| l.split_once('=')) {
            match k {
                "image" => p.image = v.into(),
                "good" => p.good = Slot::parse(v),
                "next" => p.next = Slot::parse(v),
                "trial" => p.trial = Slot::parse(v),
                "starts" => p.starts = v.parse().unwrap_or(0),
                "rescue" => p.rescue = v == "1",
                "failed" => p.failed = v.into(),
                _ => {}
            }
        }
        p
    }

    pub fn text(&self) -> String {
        let s = |s: Option<Slot>| s.map_or("", Slot::name);
        format!(
            "image={}\ngood={}\nnext={}\ntrial={}\nstarts={}\nrescue={}\nfailed={}\n",
            self.image,
            s(self.good),
            s(self.next),
            s(self.trial),
            self.starts,
            u8::from(self.rescue),
            self.failed
        )
    }

    pub fn load() -> Plan {
        Plan::parse(&std::fs::read_to_string(FILE).unwrap_or_default())
    }

    pub fn save(&self) -> Result<(), String> {
        zd1_sys::write_private(FILE, &self.text()).map_err(|e| e.to_string())
    }

    /// What starts now, None: the rescue. To be saved before it does. `holds`: whether a slot has a system.
    pub fn decide(&mut self, image: &str, holds: impl Fn(Slot) -> bool) -> Option<Slot> {
        if self.image != image {
            *self = Plan { image: image.into(), ..Plan::default() };
        }
        if let Some(s) = self.trial.take() {
            self.failed = format!("{} start", s.name());
        }
        if std::mem::take(&mut self.rescue) {
            return None;
        }
        if let Some(s) = self.next.take() {
            if holds(s) {
                self.trial = Some(s);
                return Some(s);
            }
            self.failed = format!("{} empty", s.name());
        }
        let s = self.good.filter(|s| holds(*s))?;
        if self.starts >= STARTS {
            self.starts = 0;
            self.failed = format!("{} stuck", s.name());
            return None;
        }
        self.starts += 1;
        Some(s)
    }

    /// Slot `s` couldn't even be entered, or doesn't do its work.
    pub fn broken(&mut self, s: Slot, why: &str) {
        self.failed = format!("{} {why}", s.name());
        if self.trial == Some(s) {
            self.trial = None;
        }
    }

    /// What runs does its work.
    pub fn confirm(&mut self, s: Slot) {
        if self.failed.starts_with(s.name()) {
            self.failed.clear();
        }
        (self.good, self.trial, self.starts) = (Some(s), None, 0);
    }

    /// By hand: "a", "b" or "rescue" at the next restart. A slot on trial, as an update: it has to prove itself.
    pub fn start_next(what: &str) -> Result<String, String> {
        let mut p = Plan::load();
        match Slot::parse(what) {
            Some(s) if crate::stamp(s).is_none() => return Err(format!("slot {what} holds no system")),
            Some(s) => (p.next, p.rescue) = (Some(s), false),
            None if what == "rescue" => (p.next, p.rescue) = (None, true),
            None => return Err("a, b or rescue".into()),
        }
        p.failed.clear();
        p.save()?;
        Ok(format!("{what} at the next restart"))
    }

    /// Where an update goes: never what runs, nor the way back.
    pub fn target(&self, running: Option<Slot>) -> Slot {
        running.or(self.good).map_or(Slot::A, Slot::other)
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use Slot::{A, B};

    /// A start: the file as it is after it, what started.
    fn start(p: &mut Plan, image: &str, holds: &[Slot]) -> Option<Slot> {
        *p = Plan::parse(&p.text());
        let s = p.decide(image, |s| holds.contains(&s));
        *p = Plan::parse(&p.text());
        s
    }

    #[test]
    fn as_delivered() {
        let mut p = Plan::default();
        for _ in 0..9 {
            assert_eq!(start(&mut p, "i1", &[]), None);
        }
        assert_eq!((p.target(None), p.failed.as_str()), (A, ""));
    }

    #[test]
    fn an_update_that_works() {
        let mut p = Plan::default();
        start(&mut p, "i1", &[]);
        p.next = Some(A);
        assert_eq!(start(&mut p, "i1", &[A]), Some(A));
        assert_eq!(p.trial, Some(A));
        p.confirm(A);
        for _ in 0..9 {
            assert_eq!(start(&mut p, "i1", &[A]), Some(A));
            p.confirm(A);
        }
        assert_eq!((p.target(Some(A)), p.target(None)), (B, B), "from the rescue too: the good one stays");
        p.next = Some(B);
        assert_eq!(start(&mut p, "i1", &[A, B]), Some(B));
        p.confirm(B);
        assert_eq!(start(&mut p, "i1", &[A, B]), Some(B));
        assert_eq!((p.good, p.target(Some(B))), (Some(B), A));
    }

    #[test]
    fn an_update_that_doesnt_start() {
        let mut p = Plan { image: "i1".into(), good: Some(A), next: Some(B), ..Plan::default() };
        assert_eq!(start(&mut p, "i1", &[A, B]), Some(B));
        assert_eq!(start(&mut p, "i1", &[A, B]), Some(A), "once only");
        assert_eq!(p.failed, "b start");
        p.confirm(A);
        assert_eq!(p.failed, "b start", "still to be read on the page");
        // the first one ever: the rescue
        let mut p = Plan { image: "i1".into(), next: Some(A), ..Plan::default() };
        assert_eq!(start(&mut p, "i1", &[A]), Some(A));
        assert_eq!(start(&mut p, "i1", &[A]), None);
        assert_eq!(start(&mut p, "i1", &[A]), None);
    }

    #[test]
    fn one_that_starts_but_doesnt_work() {
        let mut p = Plan { image: "i1".into(), good: Some(A), next: Some(B), ..Plan::default() };
        assert_eq!(start(&mut p, "i1", &[A, B]), Some(B));
        p.broken(B, "web");
        assert_eq!(start(&mut p, "i1", &[A, B]), Some(A));
        assert_eq!(p.failed, "b web");
    }

    #[test]
    fn the_good_one_stops_working() {
        let mut p = Plan { image: "i1".into(), good: Some(A), ..Plan::default() };
        for _ in 0..STARTS {
            assert_eq!(start(&mut p, "i1", &[A]), Some(A));
        }
        assert_eq!(start(&mut p, "i1", &[A]), None, "the rescue");
        assert_eq!(p.failed, "a stuck");
        assert_eq!(start(&mut p, "i1", &[A]), Some(A), "then another try: nobody is kept in the rescue for good");
        p.confirm(A);
        assert_eq!((p.starts, p.failed.as_str()), (0, ""));
    }

    #[test]
    fn the_rescue_when_asked() {
        let mut p = Plan { image: "i1".into(), good: Some(A), rescue: true, ..Plan::default() };
        assert_eq!(start(&mut p, "i1", &[A]), None);
        assert_eq!(start(&mut p, "i1", &[A]), Some(A));
    }

    #[test]
    fn a_new_boot_image_wins() {
        let mut p = Plan { image: "i1".into(), good: Some(A), next: Some(B), starts: 2, ..Plan::default() };
        assert_eq!(start(&mut p, "i2", &[A, B]), None);
        assert_eq!(p, Plan { image: "i2".into(), ..Plan::default() });
    }

    #[test]
    fn a_slot_erased_or_a_damaged_file() {
        let mut p = Plan { image: "i1".into(), good: Some(A), next: Some(B), ..Plan::default() };
        assert_eq!(start(&mut p, "i1", &[A]), Some(A));
        assert_eq!(p.failed, "b empty");
        assert_eq!(start(&mut p, "i1", &[]), None);
        assert_eq!(Plan::parse("\0\u{fffd}good\ngood=x\nstarts=-1\n"), Plan::default());
    }
}
