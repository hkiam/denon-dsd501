//! Frames to samples the speaker's output takes.

use crate::frames::{Codec, Head};

/// The output's lowest rate; a station below it is brought up by twos.
const LEAST: u32 = 32000;

enum Kind {
    Mp3(zd1_mp3::Decoder),
    Aac(zd1_aac::Decoder),
}

/// One format's decoder, and what it takes to bring its rate up.
struct Of {
    codec: Codec,
    rate: u32,
    channels: u8,
    kind: Kind,
    twice: Vec<Twice>,
}

#[derive(Default)]
pub struct Decoder {
    now: Option<Of>,
}

pub struct Samples {
    pub rate: u32,
    pub channels: u8,
    /// interleaved
    pub pcm: Vec<i16>,
}

impl Decoder {
    /// What comes next doesn't go on from what was.
    pub fn gap(&mut self) {
        self.now = None;
    }

    /// None: nothing to hear in this one (the first after a gap lean on what is lost).
    pub fn frame(&mut self, h: &Head, frame: &[u8]) -> Option<Samples> {
        let same = |o: &Of| (o.codec, o.rate, o.channels) == (h.codec, h.rate, h.channels);
        if !self.now.as_ref().is_some_and(same) {
            let kind = match h.codec {
                Codec::Mp3 => Kind::Mp3(zd1_mp3::Decoder::new()),
                Codec::Aac => Kind::Aac(zd1_aac::Decoder::new(h.rate, h.channels)?),
            };
            let mut twice = Vec::new();
            while h.rate << twice.len() < LEAST {
                twice.push(Twice::new(usize::from(h.channels)));
            }
            self.now = Some(Of { codec: h.codec, rate: h.rate, channels: h.channels, kind, twice });
        }
        let o = self.now.as_mut()?;
        let mut pcm = Vec::new();
        match &mut o.kind {
            Kind::Mp3(d) => {
                let i = d.decode(frame, &mut pcm)?;
                if i.channels != i32::from(h.channels) {
                    return None;
                }
            }
            Kind::Aac(d) => d.decode(&frame[h.skip..], &mut pcm).ok()?,
        }
        for t in &mut o.twice {
            pcm = t.run(&pcm);
        }
        Some(Samples { rate: o.rate << o.twice.len(), channels: o.channels, pcm })
    }
}

/// Twice the rate: every sample, and between two of them one from the 16 around (a half-band filter).
struct Twice {
    channels: usize,
    past: Vec<i16>,
}

const AROUND: usize = 16;
/// sinc(n + 1/2) under a Kaiser window (beta 5), Q15, from the middle outwards; twice their sum is one.
const HALF: [i32; AROUND / 2] = [20704, -6432, 3342, -1908, 1081, -574, 269, -98];

impl Twice {
    fn new(channels: usize) -> Twice {
        Twice { channels, past: vec![0; (AROUND - 1) * channels] }
    }

    fn run(&mut self, x: &[i16]) -> Vec<i16> {
        let ch = self.channels;
        let mut all = std::mem::take(&mut self.past);
        all.extend_from_slice(x);
        let mut out = Vec::with_capacity(x.len() * 2);
        for i in 0..x.len() / ch {
            let w = &all[i * ch..(i + AROUND) * ch];
            for c in 0..ch {
                out.push(w[(AROUND / 2 - 1) * ch + c]);
            }
            for c in 0..ch {
                let at = |k: usize| i32::from(w[k * ch + c]);
                let sum: i32 =
                    (0..AROUND / 2).map(|k| HALF[k] * (at(AROUND / 2 - 1 - k) + at(AROUND / 2 + k)) >> 2).sum();
                out.push(((sum + (1 << 12)) >> 13).clamp(-32768, 32767) as i16);
            }
        }
        self.past = all.split_off(all.len() - (AROUND - 1) * ch);
        out
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn twice_the_rate_is_the_same_tone() {
        assert_eq!(HALF.iter().sum::<i32>(), 16384);
        // a loud tone at a quarter of the band, in uneven pieces, the right channel its negative
        let tone = |i: f64| (i * 0.7).sin() * 30000.0;
        let x: Vec<i16> = (0..4000).flat_map(|i| [tone(f64::from(i)) as i16, -tone(f64::from(i)) as i16]).collect();
        let mut t = Twice::new(2);
        let y: Vec<i16> = x.chunks(258).flat_map(|p| t.run(p)).collect();
        assert_eq!(y.len(), x.len() * 2);
        for (i, f) in y.chunks(2).enumerate().skip(100) {
            let want = tone(i as f64 / 2.0 - 8.0);
            assert!((f64::from(f[0]) - want).abs() < 120.0, "{i}: {} {want}", f[0]);
            assert!((i32::from(f[0]) + i32::from(f[1])).abs() <= 2);
        }
        // the loudest square wave doesn't wrap around
        let mut t = Twice::new(1);
        let loud: Vec<i16> = (0..400).map(|i| if i / 8 % 2 == 0 { 32767 } else { -32768 }).collect();
        for (i, s) in t.run(&loud).iter().enumerate().skip(40) {
            let near = loud[(i / 2).saturating_sub(8)];
            assert!(i32::from(*s) * i32::from(near) > 0 || s.unsigned_abs() < 32760, "{i}");
        }
    }
}
