//! The two keys on the speaker that the module reads and not the PIC: NetLink on GPIO 0, WPS on GPIO 9, low while
//! pressed [HW 2026-12-30]. The stock module told the PIC of them (reg 0xF1), which locks both while there is a LAN cable.

use std::time::{Duration, Instant};

/// A level counts once it has stayed this long.
const STEADY: Duration = Duration::from_millis(50);

/// One key, debounced.
pub struct Button {
    down: bool,
    other: Option<Instant>, // the level has been another one since
}

impl Default for Button {
    /// Down: held while we start, or a line that is low for good, is no press.
    fn default() -> Button {
        Button { down: true, other: None }
    }
}

impl Button {
    /// The key's level now; whether that makes a press: once each, as it goes down.
    pub fn pressed(&mut self, now: Instant, down: bool) -> bool {
        if down == self.down {
            self.other = None;
            return false;
        }
        if now < *self.other.get_or_insert(now) + STEADY {
            return false;
        }
        (self.down, self.other) = (down, None);
        down
    }
}
