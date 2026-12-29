//! MP3 (MPEG-1/2/2.5 layer 3; layers 1 and 2 come with it) in fixed point: FFmpeg's decoder (`module/codecs/mp3`).

use std::sync::Once;

/// Bytes of a frame's header.
pub const HEADER: usize = 4;
const PADDING: usize = 64;
const MAX_SAMPLES: usize = 1152;

/// What a frame's header says.
#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct Info {
    pub rate: i32,
    pub channels: i32,
    /// per channel
    pub samples: i32,
    pub kbps: i32,
    /// bytes, the header's included
    pub frame_size: i32,
}

unsafe extern "C" {
    fn mp3_header(h: *const u8, info: *mut Info) -> i32;
    fn mp3_state_size() -> u32;
    fn mp3_init(d: *mut u8);
    fn mp3_decode(d: *mut u8, frame: *const u8, len: u32, pcm: *mut i16, info: *mut Info) -> i32;
}

/// The frame that starts here; None: none does.
pub fn header(b: &[u8]) -> Option<Info> {
    let mut i = Info::default();
    (b.len() >= HEADER && unsafe { mp3_header(b.as_ptr(), &mut i) } == 0).then_some(i)
}

/// One stream's decoder.
pub struct Decoder {
    state: Vec<u64>, // 8-byte aligned
    frame: Vec<u8>,
}

impl Default for Decoder {
    fn default() -> Decoder {
        Decoder::new()
    }
}

impl Decoder {
    pub fn new() -> Decoder {
        static TABLES: Once = Once::new();
        let mut state = vec![0u64; (unsafe { mp3_state_size() } as usize).div_ceil(8)];
        // the first makes the tables all share; the others see them made
        TABLES.call_once(|| unsafe { mp3_init(state.as_mut_ptr().cast()) });
        unsafe { mp3_init(state.as_mut_ptr().cast()) };
        Decoder { state, frame: Vec::new() }
    }

    /// One whole frame into `out` (replaced), interleaved; None: it can't be decoded.
    pub fn decode(&mut self, frame: &[u8], out: &mut Vec<i16>) -> Option<Info> {
        self.frame.clear();
        self.frame.extend_from_slice(frame);
        self.frame.resize(frame.len() + PADDING, 0);
        out.resize(MAX_SAMPLES * 2, 0);
        let mut i = Info::default();
        let d = self.state.as_mut_ptr().cast();
        let n = unsafe { mp3_decode(d, self.frame.as_ptr(), frame.len() as u32, out.as_mut_ptr(), &mut i) };
        out.truncate(n.max(0) as usize * i.channels as usize);
        (n > 0).then_some(i)
    }
}
