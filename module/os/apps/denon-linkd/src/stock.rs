//! What the Denon DSD-501's stock PIC24 firmware (501app, 2013) takes and sends over the SPI link, as its code has it
//! ([PIC address] = program counter in 501app). Nothing here is taken over from the Zeppelin's MCU firmware unless the
//! Denon's was seen to do the same. Run against the real speaker since 2026-12-28: the start, the
//! session, volume and play state [HW]; what else was seen is said where it is.

use zd1_link::PLAIN_MAX;
use zd1_link::spi::spec::player;

/// The registers used, by who writes them.
pub mod reg {
    // the module's messages: the PIC takes them all through reg 0x00 [0x1101a, 0x111f0]
    /// F: the network: [`super::net_status`]
    pub const NET_STATUS: u8 = 0x32;
    // read by the PIC itself, for its menus [menu_network, menu_fw_update]: ASCII with a NUL
    /// V: our version, 13 characters
    pub const VERSION: u8 = 0x25;
    /// V: the bootloader's version, 13 characters
    pub const BOOT_VERSION: u8 = 0x26;
    /// V: the MAC address
    pub const MAC: u8 = 0x33;
    /// V: the name servers
    pub const DNS: [u8; 2] = [0x3E, 0x3F];
    /// F, read by the PIC itself: b0 '1' = DHCP, '0' = a fixed address
    pub const DHCP: u8 = 0x37;
    /// V: the address, ASCII with a NUL
    pub const IP: u8 = 0x38;
    /// V: the display's play state: [`super::play_xml`]
    pub const PLAY_XML: u8 = 0x47;
    /// F: what streams: [`super::STREAM_AIRPLAY`]
    pub const STREAM_TYPE: u8 = 0x51;
    /// V: the time: [`super::time`]
    pub const TIME: u8 = 0xCF;
    // both ways
    /// V: the sessions (who has the speaker) and AirPlay's volume: [`super::session`], [`super::volume`]
    pub const SESSION: u8 = 0x40;
    /// V: the configuration: the PIC reads and writes the CnE by name; an answer is the bare value
    pub const CONFIG: u8 = 0x45;
    /// F: the PIC is about to cut the power (00 00) and waits for our b0 = 1
    pub const SHUTDOWN: u8 = 0xE2;
    /// V: Denon's phone app: the PIC writes the speaker's state for it here (level, sources, menus: 17 messages at once
    /// when a menu closes) and takes its commands, among them the display's title and artist [handle_remote_command].
    pub const APP: u8 = 0xF0;
    // the PIC's writes
    /// F: `20 ZONE` the clock's time zone ([`super::zone`]), `22 00` the time, please: after its start, once a day, and from
    /// its clock menu
    pub const NTP: u8 = 0xCE;
    /// F: [`super::HCR_BL2`], [`super::HCR_RESTART`], [`super::HCR_FACTORY`]
    pub const HCR: u8 = 0x28;
    /// F: 00 01 right after it took our ready; its configuration reads follow
    pub const READY_ACK: u8 = 0x49;
    /// F: b0 = 0-2: one of its sources Preset 1-3 is chosen, or play pressed there: its station, please [link_ctrl]
    pub const PRESET: u8 = 0x52;
    /// F: b0 = a key: [`super::key`]
    pub const DRC: u8 = 0x48;
    /// V: `01 "PBC"` WPS, please; `01 "PIN" SSID` from its menu; `01 "OFF"` its page was left [menu_wps_button]
    pub const WPS: u8 = 0x6C;
    // both ways
    /// V: the PIC's 14 CC 00 00: the country its board is strapped for isn't the one we answered. Ours:
    /// [`super::WPS_DOWN`], [`super::WPS_UP`].
    pub const COMMAND: u8 = 0xF1;
    // the module's
    /// F: how WPS went, for the PIC's page: [`super::WPS_JOINED`] ...
    pub const WPS_RESULT: u8 = 0x6A;
}

/// The WPS key, which hangs on the module: the PIC opens its page then, not while a LAN cable is reported.
pub const WPS_DOWN: [u8; 3] = [0x0C, 1, 1];
pub const WPS_UP: [u8; 3] = [0x0C, 0, 2];
/// "Connected"
pub const WPS_JOINED: [u8; 2] = [1, 0x30];
pub const WPS_TIMEOUT: [u8; 2] = [1, 0x35];
/// "Connection failed": any other
pub const WPS_FAILED: [u8; 2] = [1, 0x31];

/// The PIC wants the bootloader (its update mode).
pub const HCR_BL2: u16 = 0x2120;
/// The PIC is about to reset the module.
pub const HCR_RESTART: u16 = 0x2420;
/// A person chose "factory reset" in the speaker's menu; it switches the module off and on next.
pub const HCR_FACTORY: u16 = 0x2421;

/// AirPlay's session in reg 0x40, `03 01 01 CODE`; DLNA's ([`session::DLNA_LEFT`]) starts with 01.
pub mod session {
    /// module: may AirPlay have the speaker?
    pub const ASK: u8 = 0;
    /// PIC: no
    pub const REFUSED: u8 = 1;
    /// PIC: yes
    pub const ALLOWED: u8 = 2;
    /// module: then switch to it (wakes the speaker)
    pub const START: u8 = 3;
    /// PIC: switched
    pub const STARTED: u8 = 4;
    /// PIC: left for another source, or standby
    pub const LEFT: u8 = 5;

    /// PIC: DLNA's LEFT
    pub const DLNA_LEFT: [u8; 4] = [1, 1, 1, LEFT];

    pub fn message(code: u8) -> Vec<u8> {
        vec![3, 1, 1, code]
    }
    /// The PIC's word on AirPlay's session; None: something else on that register.
    pub fn parse(p: &[u8]) -> Option<u8> {
        match p {
            [3, 1, 1, code, ..] => Some(*code),
            _ => None,
        }
    }
}

/// The volume an AirPlay sender asks for, `03 03 01 ATT`: 0 the loudest, 240 the quietest, more = mute. The PIC takes it
/// only while its source is AirPlay and [`STREAM_AIRPLAY`] has been said. The attenuation is the sender's dB times -8,
/// mute 255, as the stock app sends it.
pub fn volume(percent: u32) -> Vec<u8> {
    let att = match percent.min(100) {
        0 => 0xFF,
        p => ((100 - p) * 240 / 100) as u8,
    };
    vec![3, 3, 1, att]
}
/// The same while its source is DLNA, `01 03 01 PERCENT`.
pub fn dlna_volume(percent: u32) -> Vec<u8> {
    vec![1, 3, 1, percent.min(100) as u8]
}
pub fn is_volume(p: &[u8]) -> bool {
    matches!(p, [1 | 3, 3, 1, _])
}
/// The volume a person set at the speaker, which the PIC writes in the same form while its source is AirPlay or DLNA
/// [0x247a4, 0x248ea]: percent.
pub fn volume_set(p: &[u8]) -> Option<u32> {
    match p {
        [3, 3, 1, att, ..] => Some((240 - u32::from(*att).min(240)) * 100 / 240),
        [1, 3, 1, percent, ..] => Some(u32::from(*percent).min(100)),
        _ => None,
    }
}

/// StreamFileType "AirPlay" on reg 0x51.
pub const STREAM_AIRPLAY: [u8; 2] = [0x2A, 0x00];
/// "DMR", DLNA's: counts as playing until a pause; the PIC writes its source's name over the display's lines at it.
pub const STREAM_DLNA: [u8; 2] = [0x2F, 0x00];
/// "MP3", what the stock module said for a radio station: ends the dots a preset waits with [HW 2026-12-29].
pub const STREAM_RADIO: [u8; 2] = [0x20, 0x00];

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Play {
    Playing,
    Paused,
    Empty,
}

/// The play state on reg 0x47: the PIC looks for `id="play">` anywhere and takes whole words after it [0x12124] (the
/// Zeppelin's MCU: `pl`, `pa`, `em`). The stock app's envelope around it is left out: it would fill the TX FIFO.
pub fn play_xml(p: Play) -> Vec<u8> {
    let word = match p {
        Play::Playing => "play",
        Play::Paused => "pause",
        Play::Empty => "empty",
    };
    format!("<icon id=\"play\">{word}</icon>").into_bytes()
}

/// A line of the display on reg 0xF0, `LEN+2 00 WHICH TEXT` (UTF-8), as Denon's phone app sets it and the stock module
/// names its source with [`handle_remote_command`, 0x011344].
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Line {
    Title = 0x1E,
    Artist = 0x1F,
}
/// A receiver's name on the display while no title is known.
pub fn receiver(who: u8) -> &'static str {
    match player::source_name(who) {
        Some("airplay") => "AirPlay",
        Some("spotify") => "Spotify",
        Some("snapcast") => "Snapcast",
        Some("bluetooth") => "Bluetooth",
        Some("radio") => "Internetradio",
        _ => "zd1",
    }
}

pub fn line(which: Line, text: &str) -> Vec<u8> {
    let mut text = display(text);
    loop {
        let mut m = vec![text.len() as u8 + 2, 0, which as u8];
        m.extend(text.as_bytes());
        // longer than one reply: cut, a character at a time
        if fits(&m) || text.pop().is_none() {
            return m;
        }
    }
}

/// `s` for the display, at most what one reply holds. The PIC decodes UTF-8 up to three bytes; at a longer sequence
/// (emoji) it leaves a hole of old memory in the text [utf8_to_utf16]: those go. Its font has a glyph for
/// Latin-1; the usual typographic characters are written plain.
fn display(s: &str) -> String {
    let mut o = String::new();
    for c in s.chars() {
        match c {
            '\u{2018}' | '\u{2019}' => o.push('\''),
            '\u{201C}'..='\u{201F}' => o.push('"'),
            '\u{2010}'..='\u{2015}' => o.push('-'),
            '\u{2026}' => o.push_str("..."),
            '\t' | '\u{A0}' => o.push(' '),
            c if c.is_control() || c > '\u{FFFF}' => {}
            // zero-width characters and variation selectors
            '\u{200B}'..='\u{200F}' | '\u{FE00}'..='\u{FE0F}' | '\u{FEFF}' => {}
            c => o.push(c),
        }
        if o.len() > PLAIN_MAX {
            break;
        }
    }
    o.trim().to_string()
}

/// The network on reg 0x32: b0 '0' none, '1' a fixed address, '2' DHCP, '3' link-local; b1 '1' wired, '2' Wi-Fi.
pub fn net_status(net: &Net) -> [u8; 2] {
    if net.ip.is_empty() {
        return *b"00";
    }
    let how = if net.ip.starts_with("169.254.") {
        b'3'
    } else if net.fixed {
        b'1'
    } else {
        b'2'
    };
    [how, if net.wired { b'1' } else { b'2' }]
}

/// "An address of its own, on the Wi-Fi": the PIC takes its "a LAN cable is in" back only at an address on the Wi-Fi, not
/// at "no network" [ui_update, reg 0x32; HW 2026-12-30: the cable pulled, and at the WPS key it asked to unplug it].
pub const NET_NO_CABLE: [u8; 2] = *b"32";

/// The network the speaker is on, as the PIC is told.
#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct Net {
    /// empty: none
    pub ip: String,
    pub wired: bool,
    pub fixed: bool,
}

/// The hours east of Greenwich of a time zone as the PIC writes it on reg 0xCE [time_zone_to_code]. Its number in the CnE
/// (cneDeron/TimeZone) is the place in this list: [`zone_number`].
pub fn zone(code: u8) -> Option<i64> {
    const CODES: [u8; 25] = [
        0x20, 0x1F, 0x1E, 0x1C, 0x1B, 0x1A, 0x18, 0x15, 0x13, 0x11, 0x10, 0x0F, 0x0E, 0x0D, 0x0C, 0x0B, 0x09, 0x08,
        0x07, 0x06, 0x05, 0x04, 0x03, 0x02, 0x01,
    ];
    CODES.iter().position(|&c| c == code).and_then(|i| zone_number(i as u8))
}
/// The same of a cneDeron/TimeZone: 0 = +12 ... 12 = Greenwich ... 24 = -12.
pub fn zone_number(n: u8) -> Option<i64> {
    (n <= 24).then_some(12 - i64::from(n))
}

/// The time on reg 0xCF [0xfa7a]: seconds in ten decimal digits. The PIC takes the time of day from it as it is: it has
/// to be the zone's time. Summer time isn't in it: the PIC adds that hour itself where it shows the clock
/// (cneDeron/SummerTime) [oled_show_clock].
pub fn time(unix: u64) -> Vec<u8> {
    let mut v = format!("{unix:010}").into_bytes();
    v.truncate(10);
    v.push(0);
    v
}

/// A key on reg 0x48, as the receivers know it (zd1-audio's `Event::Key`); None: one we have no use for.
pub fn key(code: u8) -> Option<&'static str> {
    match code {
        0xB0 => Some("next"),
        0xB1 => Some("prev"),
        0xB2 => Some("pause"), // stop
        0xB3 => Some("playpause"),
        0xFA => Some("play"),
        _ => None,
    }
}
/// What the PIC says of its own accord as it changes to AirPlay (DF, ahead of the session's STARTED) or away from it (DE,
/// ahead of LEFT), and more of that kind [source_changed; 9A, 04 and 1E as it changes to DLNA]: the session's codes tell
/// us the same.
pub fn not_a_press(code: u8) -> bool {
    matches!(code, 0xDE | 0xDF | 0xE1 | 0xE2 | 0xBA | 0x9A | 0x04 | 0x1E)
}
/// JBConnect's start, the only code that matters while the PIC waits for its configuration.
pub const DRC_JBCONNECT: u8 = 0x9D;

/// Whether a V reply with `data` fits the PIC's receiver: stuffed, header included, whole in the TX FIFO.
pub fn fits(data: &[u8]) -> bool {
    let stuffed = |b: &[u8]| b.iter().map(|&b| if matches!(b, 0x27 | 0xFF) { 2 } else { 1 }).sum::<usize>();
    2 + stuffed(&(data.len() as u16).to_le_bytes()) + stuffed(data) <= PLAIN_MAX
}

/// `s` cut to what the PIC's display and receiver take: printable ASCII, at most `max` characters.
pub fn ascii(s: &str, max: usize) -> String {
    s.chars().map(|c| if (' '..='~').contains(&c) { c } else { '?' }).take(max).collect()
}
