//! The host link (zd1-hostlink): the MCU's C, its conformance test and the reference. The reference encoder is the
//! host side's codec (zd1-hostlink `codec`, which host/core runs): test vectors computed by it are baked into the C
//! test.

use std::fmt::Write as _;
use zd1_hostlink::{self as host, ENUMS, MESSAGES, Message, Ty};

use crate::HOST_HEADER as HEADER;

/// The reference: messages and enums, from the spec's own words.
pub fn docs() -> String {
    let mut s = format!(
        "# Host <-> MCU protocol (generated)\n\n<!-- {HEADER} -->\n\nHow a computer on the speaker's USB port talks to our MCU firmware: typed messages over control transfers to a\nvendor interface. Defined in `protocol/host/src/lib.rs` (its header comment explains the transport); the module OS uses the crate\nitself (`module/os/apps`: denon-web and the network link, see Over the network).\n\nProtocol version {}. USB: {:04X}:{:04X}, the vendor interface of class {:02X}/{:02X}/{:02X} (interface {} in our firmware; hosts find\nit by its class, its number moves with the interfaces before it). Requests (vendor, to the interface): CALL 0x{:02X} (OUT, `wValue` = sequence number, one request), POLL 0x{:02X} (IN, up to {} bytes of\nrecords: kind, u16 length, payload; 1 = log text, 2 = reply = u16 sequence number + message, 3 = the module's console's\nbytes, while `Console` has it open), HELLO 0x{:02X} (IN, `HelloReply`, answered from the interrupt). Messages are at most {} bytes: id, then the fields in order,\nlittle-endian; `str` = u8 length + bytes, `bytes` = u16 length + bytes. Any request may be answered with `Error`.\n\n## Compatibility\n\nFirmware and tools of different ages meet, so the protocol only grows: an id is never reused, a message gains fields only\nat its end, a field never changes its type or maximum. A decoder ignores bytes after the fields it knows (a newer\npeer's) and leaves fields a shorter message doesn't reach at zero / false / empty (an older peer's); a field cut in the\nmiddle or a length over its maximum is an error. `HelloReply.requests` lists the firmware's requests; an unknown one\ngets `Error UNKNOWN`. `protocol/host/spec.lock` records every message and field there has been: `protocol/gen` refuses\na change that breaks these rules unless run with `--break`, which needs a new protocol version. Across versions the\nbase layer holds: HELLO (from the interrupt) and `Dfu` (id 0x06, unchanged since version 1), so a tool of any version\ncan put a firmware of any version into the bootloader and flash it; a tool refuses every other request to a firmware\nof another version.\n\n## The gate\n\nRequests marked gated change the speaker (or read its RAM). With the gate locked they get `Error LOCKED`; `Unlock`\nwaits up to 30 s for a press of ON/OFF on the speaker (its LED flashes purple; the press does nothing else), after\nwhich gated requests run until 10 minutes after the last one. A firmware's first start after it was flashed (its version\nisn't the one the EEPROM recorded) is unlocked the same way: whoever could flash it could change anything already, and\nan install goes on without a press. `Lock` closes it, or opens it for good (kept in the\nEEPROM, for a unit tools drive unattended). The device can't tell which program or web page is talking to it: the\npress is its own check. denon-web asks for the press and unlocks by itself when a request needs it.\n\n## Over the network\n\nThe same messages reach the speaker over the LAN through our module OS (`net.md`): a WebSocket, a Noise session, a\nclient paired once by holding ON/OFF 5 s on the speaker (`Pair`). Only the requests marked in the Network column travel: `net` ones\nour OS passes to the MCU (SPI reg 0xD9: past the gate, the pairing was the person at it), `our OS` ones it answers itself.\n\n",
        host::VERSION,
        host::usb::VID,
        host::usb::PID,
        host::usb::CLASS,
        host::usb::SUBCLASS,
        host::usb::PROTOCOL,
        host::usb::IFACE,
        host::usb::CALL,
        host::usb::POLL,
        host::POLL_MAX,
        host::usb::HELLO,
        host::MSG_MAX
    );
    s = s.replace(
        "\n\n## Compatibility",
        &format!(
            " Bulk data (`Pipe`) goes to the interface's one endpoint, bulk OUT \
        0x{:02X}, 64-byte packets; the MCU NAKs while its buffers are full.\n\n## Compatibility",
            host::usb::BULK_OUT
        ),
    );
    let ty = |t: Ty| match t {
        Ty::U8 => "u8".to_string(),
        Ty::U16 => "u16".into(),
        Ty::U32 => "u32".into(),
        Ty::Bool => "bool".into(),
        Ty::Enum(e) => format!("[{e}](#{})", e.to_lowercase()),
        Ty::Str(m) => format!("str <= {m}"),
        Ty::Bytes(m) => format!("bytes <= {m}"),
    };
    let fields = |m: &Message| {
        if m.fields.is_empty() {
            "-".to_string()
        } else {
            m.fields
                .iter()
                .map(|f| {
                    let bits = if f.mask {
                        let b: Vec<String> = m
                            .fields
                            .iter()
                            .filter_map(|g| Some(format!("0x{:02X} `{}`", m.mask_bit(g.name)?, g.name)))
                            .collect();
                        format!(" ({})", b.join(", "))
                    } else {
                        String::new()
                    };
                    format!(
                        "`{}` {}{}{bits}",
                        f.name,
                        ty(f.ty),
                        if f.doc.is_empty() { String::new() } else { format!(": {}", f.doc) }
                    )
                })
                .collect::<Vec<_>>()
                .join("<br>")
        }
    };
    s += "## Requests\n\nThe host's timeout is the request's own: the MCU answers within it, or the host gives up.\n\n| Id | Request | Gated | Network | Fields | Reply | Timeout | |\n|---|---|---|---|---|---|---|---|\n";
    for m in MESSAGES.iter().filter(|m| m.reply.is_some()) {
        let timeout = match m.wait {
            Some((f, zero)) => format!("{} s + `{f}` s (0: {zero})", m.timeout_ms / 1000),
            None => format!("{} s", m.timeout_ms as f64 / 1000.0),
        };
        writeln!(
            s,
            "| 0x{:02X} | {} | {} | {} | {} | {} | {timeout} | {}{} |",
            m.id,
            m.name,
            if m.gated { "gated" } else { "" },
            match (m.net, m.module) {
                (true, true) => "our OS",
                (true, false) => "net",
                _ => "",
            },
            fields(m).replace('|', "\\|"),
            m.reply.unwrap(),
            m.doc.replace('|', "\\|"),
            if m.emu { " The emulator's build only." } else { "" }
        )
        .unwrap();
    }
    s += "\n## Replies\n\n| Id | Reply | Fields | |\n|---|---|---|---|\n";
    for m in MESSAGES.iter().filter(|m| m.reply.is_none() && !m.module) {
        writeln!(
            s,
            "| 0x{:02X} | {} | {} | {} |",
            m.id,
            m.name,
            fields(m).replace('|', "\\|"),
            m.doc.replace('|', "\\|")
        )
        .unwrap();
    }
    s += "\n## The module's records\n\nEncoded by the module OS with this codec, relayed by the MCU (`ModRecord`), decoded by the host: the MCU's C has \
none of them. A field marked set is a setting (docs/module/settings.md): the host writes it with `SetSetting`, the key \
the field's name with dots for underscores, the value in its string form (bools `on` / `off`, enums by name); the \
module checks it against the type, the maximum and the format.\n";
    for m in MESSAGES.iter().filter(|m| m.module) {
        writeln!(s, "\n### {} (0x{:02X})\n{}\n\n| Field | Type | Setting | |\n|---|---|---|---|", m.name, m.id, m.doc)
            .unwrap();
        for f in m.fields {
            let setting = if !f.set {
                String::new()
            } else {
                let mut x = format!("`{}`", f.key());
                if !f.format.is_empty() {
                    x += &format!(", {}", f.format);
                }
                if !f.default.is_empty() {
                    x += &format!(", default `{}`", f.default);
                }
                x
            };
            writeln!(s, "| `{}` | {} | {} | {} |", f.name, ty(f.ty), setting, f.doc.replace('|', "\\|")).unwrap();
        }
    }
    s += "\n## Enums\n";
    for e in ENUMS {
        writeln!(s, "\n### {}\n{}\n\n| Value | Name | |\n|---|---|---|", e.name, e.doc).unwrap();
        for (n, v, d) in e.values {
            writeln!(s, "| {v} | {} | {d} |", n.to_uppercase()).unwrap();
        }
    }
    s
}

/// spec.lock: every message and field the protocol has had, one line each; what decides compatibility (the kind of a
/// message, each field's type and maximum, each enum value) and, for a reader, the names.
pub fn lock_text() -> String {
    let mut s = format!(
        "# protocol/host/spec.lock: every message and field the host link has had (protocol/gen keeps it).\n# Lines may be added; a changed or missing one is a break (docs/protocol/host.md, Compatibility).\nversion {}\n",
        host::VERSION
    );
    for m in MESSAGES {
        writeln!(
            s,
            "msg 0x{:02X} {} {}",
            m.id,
            if m.module {
                "record"
            } else if m.reply.is_some() {
                "request"
            } else {
                "reply"
            },
            m.name
        )
        .unwrap();
        for (i, f) in m.fields.iter().enumerate() {
            let t = match f.ty {
                Ty::U8 => "u8".to_string(),
                Ty::U16 => "u16".into(),
                Ty::U32 => "u32".into(),
                Ty::Bool => "bool".into(),
                Ty::Enum(e) => format!("enum:{e}"),
                Ty::Str(m) => format!("str:{m}"),
                Ty::Bytes(m) => format!("bytes:{m}"),
            };
            writeln!(s, "field 0x{:02X} {i} {t} {}", m.id, f.name).unwrap();
        }
    }
    for e in ENUMS {
        for (n, v, _) in e.values {
            writeln!(s, "enum {} {v} {}", e.name, n.to_uppercase()).unwrap();
        }
    }
    s
}

/// What in the old lock the current spec breaks: a message or field gone or changed, an enum value gone, another
/// version. Names may change (they are not on the wire); lines may be added.
pub fn lock_breaks(old: &str) -> Vec<String> {
    let key = |l: &str| {
        let w: Vec<&str> = l.split_whitespace().collect();
        match w.as_slice() {
            ["msg", id, kind, ..] => Some((format!("msg {id}"), kind.to_string())),
            ["field", id, i, t, ..] => Some((format!("field {id} {i}"), t.to_string())),
            ["enum", e, v, ..] => Some((format!("enum {e} {v}"), String::new())),
            ["version", v] => Some(("version".into(), v.to_string())),
            _ => None,
        }
    };
    let now: std::collections::HashMap<String, String> = lock_text().lines().filter_map(key).collect();
    old.lines()
        .filter_map(key)
        .filter_map(|(k, v)| match now.get(&k) {
            Some(n) if *n == v => None,
            Some(n) => Some(format!("{k}: was {v}, now {n}")),
            None => Some(format!("{k} ({v}) is gone")),
        })
        .collect()
}
