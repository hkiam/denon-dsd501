//! The audio frames in a station's bytes. A stream begins anywhere in a frame, and goes on anywhere after an outage.

use std::time::Duration;
use zd1_mp3 as mp3;

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Codec {
    Mp3,
    /// AAC in ADTS frames; AAC+ is this, too, with its upper half in a corner that older decoders pass over
    Aac,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Head {
    pub codec: Codec,
    pub rate: u32,
    pub channels: u8,
    /// bytes, the header's included
    pub size: usize,
    /// of the header
    pub skip: usize,
    /// per channel
    pub samples: usize,
}

impl Head {
    pub fn time(&self) -> Duration {
        Duration::from_micros(self.samples as u64 * 1_000_000 / u64::from(self.rate))
    }
    pub fn kbps(&self) -> u32 {
        (self.size as u64 * 8 * u64::from(self.rate) / self.samples as u64 / 1000) as u32
    }
}

const HEAD: usize = 9;
/// Without a frame in this much it isn't ours.
const JUNK: usize = 96 * 1024;

fn head(b: &[u8]) -> Option<Head> {
    if b.len() < HEAD || b[0] != 0xFF || b[1] & 0xE0 != 0xE0 {
        return None;
    }
    if b[1] & 0xF6 != 0xF0 {
        let i = mp3::header(b)?;
        return Some(Head {
            codec: Codec::Mp3,
            rate: i.rate as u32,
            channels: i.channels as u8,
            size: i.frame_size as usize,
            skip: 0,
            samples: i.samples as usize,
        });
    }
    // ADTS: "layer 0", which MPEG audio doesn't have
    const RATES: [u32; 13] = [96000, 88200, 64000, 48000, 44100, 32000, 24000, 22050, 16000, 12000, 11025, 8000, 7350];
    let skip = if b[1] & 1 == 1 { 7 } else { 9 };
    let size = usize::from(b[3] & 3) << 11 | usize::from(b[4]) << 3 | usize::from(b[5] >> 5);
    let h = Head {
        codec: Codec::Aac,
        rate: *RATES.get(usize::from(b[2] >> 2 & 15))?,
        channels: (b[2] & 1) << 2 | b[3] >> 6,
        size,
        skip,
        samples: 1024,
    };
    // the profile LC, one block a frame, one or two channels: all that stations send and the decoder takes
    (b[2] >> 6 == 1 && b[6] & 3 == 0 && matches!(h.channels, 1 | 2) && size > skip).then_some(h)
}

fn alike(a: &Head, b: &Head) -> bool {
    (a.codec, a.rate) == (b.codec, b.rate)
}

/// What the bytes are if they aren't ours, by how they begin.
#[derive(Debug, PartialEq, Eq)]
pub struct NotOurs;

#[derive(Default)]
pub struct Framer {
    held: Vec<u8>,
    at: usize,
    last: Option<Head>, // in step: the next frame begins at `at`
    junk: usize,        // passed over since the last frame
    pass: usize,        // of an ID3 tag, still to come
}

impl Framer {
    pub fn put(&mut self, b: &[u8]) {
        self.held.drain(..self.at);
        self.at = 0;
        let pass = self.pass.min(b.len());
        self.pass -= pass;
        self.held.extend_from_slice(&b[pass..]);
    }

    /// The next whole frame; None: more bytes first.
    pub fn next(&mut self) -> Result<Option<(Head, &[u8])>, NotOurs> {
        loop {
            let b = &self.held[self.at..];
            if b.len() < 10 {
                return Ok(None);
            }
            if self.last.is_none() {
                if b.starts_with(b"OggS") || b.starts_with(b"fLaC") {
                    return Err(NotOurs);
                }
                if b.starts_with(b"ID3") && b[3] < 16 && b[6..10].iter().all(|x| x & 0x80 == 0) {
                    let size = 10 + b[6..10].iter().fold(0, |n, x| n << 7 | usize::from(*x));
                    let here = size.min(b.len());
                    self.at += here;
                    self.pass = size - here;
                    continue;
                }
            }
            if let Some(h) = head(b) {
                let in_step = self.last.is_some_and(|l| alike(&l, &h));
                // out of step a frame is one only if another follows it: the pattern is in the audio as well
                let need = if in_step { h.size } else { h.size + HEAD };
                if b.len() < need {
                    return Ok(None);
                }
                if in_step || head(&b[h.size..]).is_some_and(|n| alike(&h, &n)) {
                    (self.last, self.junk) = (Some(h), 0);
                    let from = self.at;
                    self.at += h.size;
                    return Ok(Some((h, &self.held[from..from + h.size])));
                }
            }
            self.last = None;
            let next = b[1..].iter().position(|x| *x == 0xFF).map_or(b.len(), |i| i + 1);
            self.at += next;
            self.junk += next;
            if self.junk > JUNK {
                return Err(NotOurs);
            }
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    /// Silent MP3 frames, 128 kbit/s, 44.1 kHz.
    pub fn silence(n: usize) -> Vec<u8> {
        let mut f = vec![0u8; 417];
        f[..4].copy_from_slice(&[0xFF, 0xFB, 0x90, 0x64]);
        f.repeat(n)
    }

    fn count(f: &mut Framer) -> usize {
        let mut n = 0;
        while let Ok(Some(_)) = f.next() {
            n += 1;
        }
        n
    }

    #[test]
    fn frames_come_out_whole_however_the_bytes_come_in() {
        let all = [&b"ID3\x03\0\0\0\0\x01\0"[..], &[7; 128], &silence(1)[200..], &silence(10)].concat();
        for piece in [1, 7, 416, 417, 5000] {
            let (mut f, mut n) = (Framer::default(), 0);
            for b in all.chunks(piece) {
                f.put(b);
                n += count(&mut f);
            }
            assert!((9..=10).contains(&n), "{piece}: {n}");
        }
    }

    #[test]
    fn damage_costs_only_what_it_hit() {
        let mut b = silence(20);
        b[417 * 5..417 * 5 + 50].fill(0xFF);
        let mut f = Framer::default();
        f.put(&b);
        assert!((17..=19).contains(&count(&mut f)));
    }

    #[test]
    fn what_is_not_ours_is_said_to_be() {
        let said = |b: &[u8]| {
            let mut f = Framer::default();
            for p in b.chunks(4096) {
                f.put(p);
                match f.next() {
                    Err(NotOurs) => return true,
                    Ok(Some(_)) => return false,
                    Ok(None) => {}
                }
            }
            false
        };
        assert!(said(b"OggS\0\x02aaaaaaaaaaaaa"));
        assert!(said(&b"<html><body>gone</body></html>".repeat(5000)));
        assert!(said(&[0xFF; 200_000]));
        assert!(!said(&silence(300)));
    }

    #[test]
    fn adts_headers() {
        let mut f = vec![0u8; 200];
        // LC, 44.1 kHz, stereo, 200 bytes, no CRC
        f[..7].copy_from_slice(&[0xFF, 0xF1, 0x50, 0x80, 200 >> 3, (200u8 & 7) << 5 | 0x1F, 0xFC]);
        let h = head(&f).unwrap();
        assert_eq!((h.codec, h.rate, h.channels, h.size, h.skip), (Codec::Aac, 44100, 2, 200, 7));
    }
}
