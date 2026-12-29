//! The CnE values the stock PIC keeps in the module: it reads 30 of them after every ready and goes on only once it has
//! them all; it writes some back (the sleep time, the alarm's sources, ...). Ours are in a file, a `NAME=VALUE` a line.

use std::collections::BTreeMap;

pub const FILE: &str = "/data/zd1/denon-cne";
pub const FRIENDLY_NAME: &str = "cneDeron/Friendyname";
pub const DEVICE_NAME: &str = "Networking/IpCfg/DeviceName";
pub const COUNTRY: &str = "cneDeron/Country";
pub const TIME_ZONE: &str = "cneDeron/TimeZone";
pub const HOST_VERSION: &str = "SystemHost/HostVersion";

/// The PIC's reads after ready, in its order, and the values until it writes others: the factory's, but set up (the 2s of the
/// factory make the PIC ask for language and clock) and for a German unit, as the one at hand was. HostVersion is the
/// PIC's own firmware version; it writes it when it differs. The PIC matches the
/// answers by their order alone [0xfe44 ff.]: one too few and it resets the module 9 s after ready, one too many or
/// out of order and every later value lands in the wrong place.
pub const BOOT: [(&str, &str); 30] = [
    ("cneDeron/Contrast", "255"),
    ("CommunicationSettings/Shell", "UART1"),
    ("cneDeron/MaxVol", "99"),
    ("cneDeron/StarVolume", "100"),
    ("cneDeron/CurrentVolume", "22"),
    ("cneDeron/Source", "0"),
    ("cneDeron/AutoAdjust", "1"),
    (TIME_ZONE, "11"),
    ("cneDeron/SummerTime", "0"),
    (FRIENDLY_NAME, "Cocoon Home"),
    ("cneDeron/Language", "3"),
    ("cneDeron/SleepTime", "30"),
    (HOST_VERSION, "510"),
    ("cneDeron/SourceName1", "iPod"),
    ("cneDeron/SourceName2", "AUX"),
    ("cneDeron/SourceName3", "Internet Radio "),
    ("cneDeron/SourceName4", "Preset1"),
    ("cneDeron/SourceName5", "Preset2"),
    ("cneDeron/SourceName6", "Preset3"),
    ("cneDeron/SourceName7", "Preset4"),
    ("cneDeron/SourceName8", "Preset5"),
    ("cneDeron/SourceName9", "Preset6"),
    ("cneDeron/SourceName10", "Music Server "),
    ("cneDeron/SourceName11", "USB"),
    (DEVICE_NAME, "Cocoon Home"),
    (COUNTRY, "3"),
    ("cneDeron/AutoStandby", "1"),
    ("cneDeron/NetworkSetup", "1"),
    ("cneDeron/LanguageSetup", "1"),
    ("cneDeron/ClockSetup", "1"),
];

/// The longest value kept: what an answer has room for.
const VALUE_MAX: usize = 48;
/// The names the PIC writes besides [`BOOT`] are few; a broken write must not fill the file.
const NAMES_MAX: usize = 64;

#[derive(Default)]
pub struct Cne {
    values: BTreeMap<String, String>,
}

impl Cne {
    pub fn parse(text: &str) -> Cne {
        let values = text.lines().filter_map(|l| l.split_once('=')).map(|(n, v)| (n.into(), v.into())).collect();
        Cne { values }
    }

    pub fn text(&self) -> String {
        self.values.iter().map(|(n, v)| format!("{n}={v}\n")).collect()
    }

    /// A value: the one written, else the factory's. None: a name we don't know.
    pub fn get(&self, name: &str) -> Option<&str> {
        self.values.get(name).map(String::as_str).or_else(|| BOOT.iter().find(|(n, _)| *n == name).map(|&(_, v)| v))
    }

    /// Whether it changed anything; Err: not a value we keep.
    pub fn set(&mut self, name: &str, value: &str) -> Result<bool, &'static str> {
        let clean = |s: &str| s.chars().all(|c| (' '..='~').contains(&c));
        if name.is_empty() || !clean(name) || name.contains('=') || !clean(value) || value.len() > VALUE_MAX {
            return Err("not a value");
        }
        if self.get(name) == Some(value) {
            return Ok(false);
        }
        if !self.values.contains_key(name) && self.values.len() >= NAMES_MAX {
            return Err("too many names");
        }
        self.values.insert(name.into(), value.into());
        Ok(true)
    }
}
