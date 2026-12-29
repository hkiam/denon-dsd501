//! The speaker as its PIC runs it, for the page (apps/denon-web): what the PIC tells Denon's phone app on reg 0xF0
//! (level, source, display, clock, standby) and the commands it takes there [ui_refresh, handle_remote_command]. The
//! commands' forms are the PIC code's; which of them were seen to work on the speaker: denon/README.md.

use crate::stock;

/// What the PIC last said; None: not yet.
#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct Panel {
    /// 0-99
    pub volume: Option<u8>,
    pub muted: Option<bool>,
    /// the loudest it goes: 99 = no limit
    pub max: Option<u8>,
    /// the volume it starts with; 100: the last one
    pub start: Option<u8>,
    pub source: Option<&'static str>,
    /// not in standby
    pub on: Option<bool>,
    /// minutes left; 0: off
    pub sleep: Option<u8>,
    /// the display: 0 off ... 3
    pub brightness: Option<u8>,
    /// a place in [`LANGUAGES`]
    pub language: Option<u8>,
    /// the clock from the network (else set by hand)
    pub clock_auto: Option<bool>,
    pub summer: Option<bool>,
    /// hours east of Greenwich
    pub zone: Option<i64>,
    /// the network stays on in standby
    pub net_standby: Option<bool>,
    pub auto_standby: Option<bool>,
    /// a black speaker (else white)
    pub black: Option<bool>,
}

/// The display's languages by the PIC's code for them on reg 0xF0.
pub const LANGUAGES: [&str; 10] = ["en", "es", "fr", "de", "nl", "ru", "it", "sv", "zh", "ja"];

/// The questions whose answers make a [`Panel`].
pub const QUESTIONS: [u8; 14] = [0x01, 0x04, 0x0E, 0x11, 0x14, 0x17, 0x23, 0x34, 0x38, 0x53, 0x57, 0x63, 0x65, 0x67];

/// The PIC's receipt for a command: `03 00 51 COMMAND`.
const RECEIPT: u8 = 0x51;

/// A message on reg 0xF0, `LEN 00 COMMAND DATA`: LEN is the data's and 2, as in the PIC's own (a text's length is LEN - 2
/// to it).
pub fn message(command: u8, data: &[u8]) -> Vec<u8> {
    [&[data.len() as u8 + 2, 0, command], data].concat()
}
/// A question: the command alone.
pub fn ask(question: u8) -> Vec<u8> {
    message(question, &[])
}

impl Panel {
    /// One of the PIC's messages. Whether it was one of these.
    pub fn take(&mut self, p: &[u8]) -> bool {
        // the length inside is wrong in some (45, 4F, 50): the register's own counts
        let [_, _, command, d @ ..] = p else { return false };
        let flag = |d: &[u8]| Some(*d.first()? != 0);
        match (*command, d) {
            (0x02, [v, ..]) => {
                self.volume = Some((*v).min(99));
                if let [_, _, _, _, max, ..] = d {
                    self.max = Some(if *max == 0 { 99 } else { (*max).min(99) });
                }
            }
            (0x05, [id, ..]) => self.source = Some(source(*id)),
            (0x0F, [_, max, ..]) => self.max = Some(if *max == 0 { 99 } else { (*max).min(99) }),
            (0x12, [b, ..]) if *b <= 3 => self.brightness = Some(*b),
            (0x15, [l, ..]) if usize::from(*l) < LANGUAGES.len() => self.language = Some(*l),
            (0x18, [on, left, ..]) => self.sleep = Some(if *on == 0 { 0 } else { *left }),
            (0x24, [on, v, ..]) => self.start = Some(if *on == 0 { 100 } else { (*v).min(99) }),
            (0x35, [by_hand, _, _, summer, ..]) => {
                (self.clock_auto, self.summer) = (Some(*by_hand == 0), Some(*summer != 0));
            }
            (0x39, d) => self.black = flag(d),
            (0x54, d) => self.muted = flag(d),
            (0x58, [z, ..]) => self.zone = z.checked_sub(ZONE).and_then(stock::zone_number),
            (0x64, d) => self.on = flag(d),
            (0x66, d) => self.net_standby = flag(d),
            (0x68, d) => self.auto_standby = flag(d),
            _ => return false,
        }
        true
    }

    /// `KEY=VALUE` pairs by blanks, the keys [`commands`] takes; what isn't known is left out.
    pub fn text(&self) -> String {
        let n = |k: &str, v: Option<u8>| v.map(|v| format!(" {k}={v}")).unwrap_or_default();
        let b = |k: &str, v: Option<bool>| v.map(|v| format!(" {k}={}", if v { "on" } else { "off" }));
        let mut s = n("volume", self.volume) + &n("max", self.max) + &n("start", self.start);
        s += &n("sleep", self.sleep);
        s += &n("brightness", self.brightness);
        for (k, v) in [
            ("mute", self.muted),
            ("power", self.on),
            ("summer", self.summer),
            ("netstandby", self.net_standby),
            ("autostandby", self.auto_standby),
            ("black", self.black),
        ] {
            s += &b(k, v).unwrap_or_default();
        }
        if let Some(l) = self.language {
            s += &format!(" language={}", LANGUAGES[usize::from(l)]);
        }
        if let Some(a) = self.clock_auto {
            s += if a { " clock=auto" } else { " clock=manual" };
        }
        if let Some(z) = self.zone {
            s += &format!(" zone={z}");
        }
        if let Some(x) = self.source {
            s += &format!(" source={x}");
        }
        s
    }
}

/// The zone on reg 0xF0: its CnE number and this.
const ZONE: u8 = 38;

/// Its source DLNA, which the stock module's DLNA player had: Bluetooth's here. The PIC cuts the USB socket's power at
/// the change to AirPlay and gives it back only at the one away from it; DLNA is the source that plays the module's sound
/// with the power on [source_changed; HW 2026-12-28].
const DLNA: u8 = 9;
/// Change to it, from any source and from standby. The PIC says [`is_dlna`] then [ui_refresh].
pub fn to_dlna() -> Vec<u8> {
    message(0x03, &[DLNA])
}
/// Whether the PIC says its source, and whether that is DLNA.
pub fn is_dlna(p: &[u8]) -> Option<bool> {
    source_id(p).map(|id| id == DLNA)
}
/// Its sources Preset 1-3, which the stock module played radio stations for: 1-3, or 0 for another source.
pub fn preset(p: &[u8]) -> Option<u8> {
    source_id(p).map(|id| if (PRESET..PRESET + 3).contains(&id) { id - PRESET + 1 } else { 0 })
}
fn source_id(p: &[u8]) -> Option<u8> {
    match p {
        [_, _, 0x05, id, ..] => Some(*id),
        _ => None,
    }
}
const PRESET: u8 = 3;
/// The level (0-99) for a volume in percent of the loudest it may go, and back.
pub fn level(percent: u32, max: u8) -> u8 {
    ((percent.min(100) * u32::from(max) + 50) / 100) as u8
}
pub fn percent(level: u8, max: u8) -> u32 {
    ((u32::from(level) * 100 + u32::from(max) / 2) / u32::from(max.max(1))).min(100)
}

fn source(id: u8) -> &'static str {
    match id {
        0x00 => "dock",
        0x01 => "aux",
        0x03 => "preset1",
        0x04 => "preset2",
        0x05 => "preset3",
        DLNA => "bluetooth",
        0x0A => "usb",
        0x0B => "net", // AirPlay: whichever of our receivers
        _ => "other",
    }
}

/// The messages that set KEY to VALUE; None: no such key, or not a value of it. A question at the end where the PIC
/// doesn't say the new value by itself.
pub fn commands(key: &str, value: &str) -> Option<Vec<Vec<u8>>> {
    let on = || match value {
        "on" => Some(1u8),
        "off" => Some(0),
        _ => None,
    };
    let upto = |max: u8| value.parse::<u8>().ok().filter(|v| *v <= max);
    Some(match key {
        "volume" => vec![message(0x00, &[upto(99)?])],
        "mute" => vec![message(0x55, &[on()?]), ask(0x53)],
        "source" => {
            let id = match value {
                "dock" => 0,
                "aux" => 1,
                "preset1" => 3,
                "preset2" => 4,
                "preset3" => 5,
                _ => return None,
            };
            vec![message(0x03, &[id]), ask(0x04), ask(0x63)]
        }
        "power" => vec![message(0x62, &[on()?]), ask(0x63)],
        "sleep" => vec![message(0x16, &[upto(240)?]), ask(0x17)],
        "brightness" => vec![message(0x10, &[upto(3)?])],
        "language" => vec![message(0x13, &[LANGUAGES.iter().position(|l| *l == value)? as u8])],
        // the value first, then "use it"
        "max" => match upto(99)? {
            99 => vec![message(0x0D, &[0]), message(0x0D, &[1])],
            v @ 10.. => vec![message(0x0D, &[2, v]), message(0x0D, &[1])],
            _ => return None, // a speaker nobody hears any more
        },
        "start" => match upto(100)? {
            100 => vec![message(0x22, &[0, 0])],
            v => vec![message(0x22, &[1, v])],
        },
        "clock" if value == "auto" => vec![message(0x31, &[1])],
        "clock" => {
            let (h, m) = value.split_once(':')?;
            let (h, m) = (h.parse::<u8>().ok()?, m.parse::<u8>().ok()?);
            if h > 23 || m > 59 {
                return None;
            }
            vec![message(0x31, &[0, h, m])]
        }
        "summer" => vec![message(0x33, &[on()?])],
        "zone" => {
            let h = value.parse::<i64>().ok().filter(|h| (-12..=12).contains(h))?;
            vec![message(0x32, &[(12 - h) as u8 + ZONE])]
        }
        "netstandby" => vec![message(0x5B, &[on()?])],
        "autostandby" => vec![message(0x5C, &[on()?])],
        _ => return None,
    })
}

/// The PIC took a command.
pub fn receipt(p: &[u8]) -> bool {
    matches!(p, [_, _, RECEIPT, ..])
}

/// The factory's values, as `cne::BOOT` has them.
pub const DEFAULTS: [(&str, &str); 9] = [
    ("max", "99"),
    ("start", "100"),
    ("brightness", "3"),
    ("language", "de"),
    ("sleep", "0"),
    ("clock", "auto"),
    ("summer", "off"),
    ("netstandby", "on"),
    ("autostandby", "on"),
];
