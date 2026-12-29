//! What the page's server needs of the speaker (the real one: `imp`; for the tests and for working on the page: one that
//! isn't there), and what it shows live.

use crate::auth::Store;
use serde_json::Value;
use std::sync::{Condvar, Mutex};
use std::time::Duration;

pub trait Speaker: Send + Sync + 'static {
    fn live(&self) -> &Live;
    /// A line to denon-linkd.
    fn say(&self, line: &str) -> Result<(), String>;
    /// A command to denon-bt; its status comes back with what is live.
    fn bluetooth(&self, line: &str) -> Result<(), String>;
    /// A command to denon-radio (its `run.rs`), its answer; Err: it isn't there.
    fn radio(&self, command: &Value) -> Result<Value, String>;
    /// Every setting, the known networks, the paired senders, what the speaker is.
    fn settings(&self) -> Value;
    /// A setting or an action of zd1-settings.
    fn set(&self, key: &str, value: &str) -> Result<(), String>;
    /// A setting as it is stored (empty: the default).
    fn stored(&self, key: &str) -> String;
    /// `scan` (Wi-Fi) or `servers` (Snapcast).
    fn list(&self, what: &str) -> Result<Value, String>;
    /// Whether somebody presses play/pause at the speaker within half a minute.
    fn pressed(&self) -> bool;
    /// The password's hash.
    fn password(&self) -> String;
    /// None: the delivered one.
    fn set_password(&self, hash: Option<&str>) -> Result<(), String>;
    fn password_is_delivered(&self) -> bool;
    fn store(&self) -> Store;
    fn save(&self, s: &Store) -> Result<(), String>;
    /// 32 random bytes in hex.
    fn random(&self) -> String;
    fn log(&self, name: &str) -> Option<String>;
    fn restart(&self);
    /// An update file into the slot not in use, to be started at the next restart: its version. Err: zd1-slot's word
    /// for why not (`package::Refused`).
    fn update(&self, from: &mut dyn std::io::Read) -> Result<String, String>;
    /// "a", "b" or "rescue" at the next restart, once.
    fn start_next(&self, what: &str) -> Result<(), String>;
}

/// The newest state, for everybody who looks.
pub struct Live {
    now: Mutex<(u64, Value)>,
    changed: Condvar,
}

impl Default for Live {
    fn default() -> Live {
        Live { now: Mutex::new((1, Value::Null)), changed: Condvar::new() }
    }
}

impl Live {
    pub fn get(&self) -> Value {
        self.now.lock().unwrap().1.clone()
    }
    pub fn update(&self, f: impl FnOnce(&mut Value)) {
        let mut n = self.now.lock().unwrap();
        let mut v = n.1.clone();
        f(&mut v);
        if v != n.1 {
            *n = (n.0 + 1, v);
            self.changed.notify_all();
        }
    }
    /// What is newer than `seen`, or None after `wait`.
    pub fn after(&self, seen: u64, wait: Duration) -> Option<(u64, String)> {
        let n = self.now.lock().unwrap();
        let (n, _) = self.changed.wait_timeout_while(n, wait, |n| n.0 <= seen).unwrap();
        (n.0 > seen).then(|| (n.0, n.1.to_string()))
    }
}
