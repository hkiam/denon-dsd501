//! The phone's clock against ours: it sends by its own, a few frames a second more or fewer than the speaker plays, and
//! the queue would run full or dry within minutes. The queue's level says which way; packets are then stretched or
//! shortened by one frame (0.2 % for some seconds) until it is back.

/// Before the level says anything: the prebuffer, the device's own buffer filling.
const SETTLE: usize = 3;
const LEAST_MS: i64 = 60;
const START_MS: i64 = 15;
const END_MS: i64 = 3;
/// A jump, not drift: the output waited for more after a stall, and has it on purpose.
const JUMP_MS: i64 = 100;

pub struct Clock {
    second: i64, // frames
    sum: i64,    // of level * frames, over the second
    frames: i64,
    seconds: usize,
    last: i64,
    target: Option<i64>,
    bend: i64,
}

impl Clock {
    pub fn new(rate: u32) -> Clock {
        Clock { second: i64::from(rate), sum: 0, frames: 0, seconds: 0, last: 0, target: None, bend: 0 }
    }

    fn ms(&self, ms: i64) -> i64 {
        ms * self.second / 1000
    }

    /// A packet of `frames` comes on top of `queued`: how many frames more (or fewer) it should have.
    pub fn packet(&mut self, frames: usize, queued: usize) -> i64 {
        self.sum += queued as i64 * frames as i64;
        self.frames += frames as i64;
        if self.frames >= self.second {
            let level = self.sum / self.frames;
            (self.sum, self.frames) = (0, 0);
            self.seconds += 1;
            self.look(level);
        }
        self.bend
    }

    fn look(&mut self, level: i64) {
        let last = std::mem::replace(&mut self.last, level);
        if self.seconds <= SETTLE {
            return;
        }
        let target = match self.target {
            Some(t) if level - last < self.ms(JUMP_MS) => t,
            _ => *self.target.insert(level.max(self.ms(LEAST_MS))),
        };
        let off = level - target;
        if off.abs() > self.ms(START_MS) {
            self.bend = -off.signum();
        } else if off.abs() < self.ms(END_MS) || off.signum() == self.bend {
            self.bend = 0;
        }
    }
}

/// `samples` (two channels) as one frame more or fewer, the first and the last kept.
#[cfg_attr(not(target_os = "linux"), allow(dead_code))] // `run` plays there
pub fn bend(samples: &[i16], by: i64) -> Vec<i16> {
    let n = samples.len() / 2;
    let m = (n as i64 + by) as usize;
    if n < 8 || by == 0 {
        return samples.to_vec();
    }
    let mut out = Vec::with_capacity(m * 2);
    for i in 0..m {
        let at = i * (n - 1);
        let (k, part) = (at / (m - 1), (at % (m - 1)) as i32);
        for ch in 0..2 {
            let a = i32::from(samples[k * 2 + ch]);
            let b = i32::from(samples[(k + 1).min(n - 1) * 2 + ch]);
            out.push((a + (b - a) * part / (m - 1) as i32) as i16);
        }
    }
    out
}

#[cfg(test)]
mod tests {
    use super::*;

    /// Half an hour of packets from a phone `ppm` off; the queue's lowest and highest level after the first minute, ms.
    fn half_an_hour(ppm: f64) -> (i64, i64) {
        let (mut clock, packet) = (Clock::new(44100), 640usize);
        let (mut queued, mut due) = (2800.0f64, 0.0);
        let (mut low, mut high) = (i64::MAX, 0);
        for n in 0..(1800 * 44100 / packet) {
            let by = clock.packet(packet, queued.max(0.0) as usize);
            queued += packet as f64 + by as f64;
            // the speaker takes a kilobyte of frames at a time
            due += packet as f64 / (1.0 + ppm / 1e6);
            while due >= 1024.0 {
                (due, queued) = (due - 1024.0, queued - 1024.0);
            }
            if n > 60 * 44100 / packet {
                let ms = (queued / 44.1) as i64;
                (low, high) = (low.min(ms), high.max(ms));
            }
        }
        (low, high)
    }

    #[test]
    fn the_queue_stays_where_it_was_whatever_the_phones_clock() {
        for ppm in [-300.0, -50.0, 0.0, 50.0, 300.0] {
            let (low, high) = half_an_hour(ppm);
            assert!(low > 10 && high < 120, "{ppm} ppm: {low}..{high} ms");
        }
    }

    #[test]
    fn a_deeper_prebuffer_is_kept() {
        let mut c = Clock::new(1000);
        for _ in 0..10 {
            assert_eq!(c.packet(1000, 100), 0);
        }
        for _ in 0..10 {
            assert_eq!(c.packet(1000, 350), 0);
        }
    }

    #[test]
    fn a_frame_more_or_fewer_leaves_no_step() {
        let ramp: Vec<i16> = (0..640).flat_map(|i| [i * 50, -i * 50]).collect();
        for by in [-1i64, 1] {
            let b = bend(&ramp, by);
            assert_eq!(b.len() as i64, 1280 + 2 * by);
            assert_eq!((b[0], b[b.len() - 2]), (0, 639 * 50));
            assert!(b.chunks(2).zip(b.chunks(2).skip(1)).all(|(a, b)| (48..=52).contains(&(b[0] - a[0]))));
        }
        assert_eq!(bend(&ramp, 0), ramp);
    }
}
