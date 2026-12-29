//! denon-radio: internet radio for the Denon DSD-501. A station is an address that sends MP3 or AAC without end; it is
//! played through zd1-audio and shown and operated through denon-linkd, like the other receivers. The speaker's source
//! key goes through three stations (the PIC's sources 1-3, `preset1` ... from denon-linkd).
//!
//!   denon-radio [--device hw:0,0] [--dir /data/zd1/radio] [-v]
//!   denon-radio --ask '{"do":"status"}'      one command to the running one (run.rs has them), its answer
//!
//! `net` opens a station's address (redirects, playlists, TLS, the titles in the stream), `buffer` holds what came ahead
//! of the sound, `frames` finds the audio frames in it, `decode` makes samples, `radio` runs all that and gets it through
//! outages, `store` keeps the stations.
//!
//! What goes wrong and what comes of it: README.md.

mod buffer;
mod decode;
mod frames;
mod net;
mod radio;
mod store;
#[cfg(test)]
mod tests;

pub use net::Trouble;
pub use radio::{Out, Radio, State, Times};
pub use store::{Station, Store};

#[cfg(target_os = "linux")]
mod run;
#[cfg(target_os = "linux")]
pub use run::main;
#[cfg(not(target_os = "linux"))]
pub fn main() {
    eprintln!("denon-radio: for the speaker (Linux) only");
}
