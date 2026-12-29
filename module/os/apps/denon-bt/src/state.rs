//! What btd says and what a person wants, apart from sound: host-testable.

use std::time::{Duration, Instant};

/// Pairing asked for while no adapter is there.
pub const WISH: Duration = Duration::from_secs(120);
/// Pairing ends by itself.
pub const PAIRING: Duration = Duration::from_secs(180);

/// As /run/denon-bt answers: `adapter=on pairing=off phones=1 peer=NAME`, separated by tabs.
#[derive(Clone, Debug, Default, PartialEq)]
pub struct Status {
    pub adapter: bool,
    pub pairing: bool,
    pub phones: u32,
    /// the connected phone's name (its address until it said one); empty: none
    pub peer: String,
}

impl std::fmt::Display for Status {
    fn fmt(&self, f: &mut std::fmt::Formatter) -> std::fmt::Result {
        let on = |b| if b { "on" } else { "off" };
        let peer = self.peer.replace(|c: char| c.is_control(), " ");
        write!(f, "adapter={}\tpairing={}\tphones={}\tpeer={peer}", on(self.adapter), on(self.pairing), self.phones)
    }
}

/// What a line of btd's means outside this module.
#[derive(Debug, PartialEq)]
pub enum Said {
    Ready,
    Peer(bool),
    Stream(u32),
    Stop,
    /// percent
    Volume(u32),
    Track,
    Nothing,
}

#[derive(Default)]
pub struct State {
    pub status: Status,
    pub title: String,
    pub artist: String,
    wish: Option<Instant>,  // pairing asked for, without an adapter
    until: Option<Instant>, // pairing asked for ends
    told: Option<u32>,      // the volume the phone has, percent
}

/// A phone's volume has 0-127, the speaker's 0-100.
fn percent(v: u32) -> u32 {
    (v.min(127) * 100 + 63) / 127
}
fn of_127(percent: u32) -> u32 {
    (percent.min(100) * 127 + 50) / 100
}

impl State {
    pub fn said(&mut self, line: &str) -> Said {
        let (what, arg) = line.split_once(' ').unwrap_or((line, ""));
        match what {
            "ready" => {
                self.status.adapter = true;
                return Said::Ready;
            }
            "pairing" => self.status.pairing = arg == "on",
            "phones" => self.status.phones = arg.parse().unwrap_or(0),
            "peer" => {
                (self.title, self.artist) = Default::default();
                self.told = None;
                self.status.peer = arg.strip_prefix("on ").unwrap_or("").into();
                if !self.status.peer.is_empty() {
                    self.until = None; // whom it was for
                }
                return Said::Peer(!self.status.peer.is_empty());
            }
            "name" if !self.status.peer.is_empty() && !arg.trim().is_empty() => self.status.peer = arg.trim().into(),
            "stream" => return arg.parse().map_or(Said::Nothing, Said::Stream),
            "stop" => return Said::Stop,
            "volume" => {
                let Ok(v) = arg.parse() else { return Said::Nothing };
                let v = percent(v);
                if self.told.replace(v) != Some(v) {
                    return Said::Volume(v);
                }
            }
            "title" | "artist" => {
                let at = if what == "title" { &mut self.title } else { &mut self.artist };
                if at != arg {
                    *at = arg.into();
                    return Said::Track;
                }
            }
            _ => {}
        }
        Said::Nothing
    }

    /// btd is gone, with its adapter.
    pub fn gone(&mut self) {
        self.status = Status { phones: self.status.phones, ..Status::default() };
        (self.title, self.artist, self.told) = Default::default();
    }

    /// A command from the page or a shell: the line for btd.
    pub fn command(&mut self, line: &str, now: Instant) -> Result<Option<String>, String> {
        match line {
            "" => return Ok(None),
            "pairing on" if !self.status.adapter => {
                self.wish = Some(now + WISH);
                return Ok(None);
            }
            "pairing on" => self.until = Some(now + PAIRING),
            "pairing off" => (self.wish, self.until) = (None, None),
            "connect" | "disconnect" | "forget" if self.status.adapter => {}
            "connect" | "disconnect" | "forget" => return Err("no Bluetooth adapter".into()),
            _ => return Err(format!("no command {line}")),
        }
        Ok(self.status.adapter.then(|| line.to_string()))
    }

    /// Now and then (and once btd is ready): lines for btd. `level`: the speaker's volume.
    pub fn tick(&mut self, now: Instant, level: Option<u32>) -> Vec<String> {
        let mut lines = Vec::new();
        if !self.status.adapter {
            return lines;
        }
        if self.wish.take().is_some_and(|t| now < t) {
            self.until = Some(now + PAIRING);
            lines.push("pairing on".into());
        }
        if self.until.is_some_and(|t| now >= t) {
            self.until = None;
            lines.push("pairing off".into());
        }
        if let Some(v) = level
            && self.told.replace(v) != Some(v)
        {
            lines.push(format!("volume {}", of_127(v)));
        }
        lines
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn every_volume_goes_there_and_back_and_no_echo_returns() {
        for p in 0..=100 {
            assert_eq!(percent(of_127(p)), p);
        }
        let mut s = State::default();
        let now = Instant::now();
        assert!(s.tick(now, Some(30)).is_empty(), "nobody to tell");
        assert_eq!(s.said("ready 00:11"), Said::Ready);
        assert_eq!(s.tick(now, Some(30)), ["volume 38"]);
        assert!(s.tick(now, Some(30)).is_empty());
        assert_eq!(s.said("volume 64"), Said::Volume(50));
        assert!(s.tick(now, Some(50)).is_empty());
        assert_eq!(s.said("volume 64"), Said::Nothing);
        s.said("peer on 22:33");
        assert_eq!(s.tick(now, Some(50)), ["volume 64"], "a new phone hears it");
    }

    #[test]
    fn pairing_waits_for_the_adapter_and_ends() {
        let mut s = State::default();
        let t = Instant::now();
        assert_eq!(s.command("pairing on", t), Ok(None));
        s.said("ready 00:11");
        assert_eq!(s.tick(t + Duration::from_secs(20), None), ["pairing on"]);
        assert!(s.tick(t + Duration::from_secs(100), None).is_empty());
        assert_eq!(s.tick(t + Duration::from_secs(201), None), ["pairing off"]);
        s.gone();
        s.command("pairing on", t).unwrap();
        s.said("ready 00:11");
        assert!(s.tick(t + WISH, None).is_empty(), "too late");
        s.command("pairing on", t).unwrap();
        s.said("peer on 22:33");
        assert!(s.tick(t + PAIRING, None).is_empty(), "somebody came");
        s.gone();
        assert!(s.command("forget", t).is_err() && s.command("rm", t).is_err());
    }

    #[test]
    fn the_status_is_one_line_whatever_a_phone_is_called() {
        let mut s = State::default();
        s.said("ready 00:11");
        s.said("phones 2");
        s.said("peer on 22:33");
        s.said("name a\tb");
        assert_eq!(s.status.to_string(), "adapter=on\tpairing=off\tphones=2\tpeer=a b");
        assert_eq!(s.said("title x"), Said::Track);
        s.said("peer off");
        assert_eq!((s.title.as_str(), s.status.peer.as_str()), ("", ""));
    }
}
