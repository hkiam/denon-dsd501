//! What came from the station and hasn't been played: seconds of it, still compressed, so an outage isn't heard at once.
//! The titles and the places where a connection was lost lie in it at their time.

use crate::frames::Head;
use std::collections::VecDeque;
use std::sync::atomic::{AtomicBool, Ordering};
use std::sync::{Condvar, Mutex};
use std::time::{Duration, Instant};

/// 32 s at 128 kbit/s, 13 s at 320.
const MAX_BYTES: usize = 512 * 1024;
const MAX_TIME: Duration = Duration::from_secs(30);

#[derive(Debug, PartialEq)]
pub enum Item {
    Frame(Head, Box<[u8]>),
    Title(String),
    /// from another connection: what came before doesn't go on here
    Gap,
}

#[derive(Default)]
struct Held {
    items: VecDeque<Item>,
    bytes: usize,
    time: Duration,
}

#[derive(Default)]
pub struct Buffer {
    held: Mutex<Held>,
    changed: Condvar,
    over: AtomicBool,
}

impl Buffer {
    /// Nobody plays it any more: whoever waits here goes on, what it held is gone.
    pub fn end(&self) {
        self.over.store(true, Ordering::Relaxed);
        *self.held.lock().unwrap() = Held::default();
        self.changed.notify_all();
    }

    pub fn ended(&self) -> bool {
        self.over.load(Ordering::Relaxed)
    }

    /// How long what is here plays.
    pub fn ahead(&self) -> Duration {
        self.held.lock().unwrap().time
    }

    /// Waits while it is full: the station then waits, too.
    pub fn put(&self, item: Item) {
        let h = self.held.lock().unwrap();
        let full = |h: &mut Held| !self.ended() && (h.bytes > MAX_BYTES || h.time > MAX_TIME);
        let mut h = self.changed.wait_while(h, full).unwrap();
        if self.ended() {
            return;
        }
        if let Item::Frame(head, b) = &item {
            h.bytes += b.len();
            h.time += head.time();
        }
        h.items.push_back(item);
        self.changed.notify_all();
    }

    /// The next; None: nothing within `wait`.
    pub fn take(&self, wait: Duration) -> Option<Item> {
        let h = self.held.lock().unwrap();
        let nothing = |h: &mut Held| !self.ended() && h.items.is_empty();
        let mut h = self.changed.wait_timeout_while(h, wait, nothing).unwrap().0;
        let item = h.items.pop_front()?;
        if let Item::Frame(head, b) = &item {
            h.bytes -= b.len();
            h.time -= head.time();
        }
        self.changed.notify_all();
        Some(item)
    }

    /// Until so much is here, or `until`.
    pub fn fill(&self, ahead: Duration, until: Instant) {
        let h = self.held.lock().unwrap();
        let left = until.saturating_duration_since(Instant::now());
        let few = |h: &mut Held| !self.ended() && h.time < ahead && h.bytes <= MAX_BYTES;
        drop(self.changed.wait_timeout_while(h, left, few).unwrap());
    }

    /// `for_` passes, or it ends.
    pub fn rest(&self, for_: Duration) {
        let h = self.held.lock().unwrap();
        drop(self.changed.wait_timeout_while(h, for_, |_| !self.ended()).unwrap());
    }
}
