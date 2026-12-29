//! denon-bt: the Denon DSD-501 as a Bluetooth loudspeaker, through an adapter in its USB socket (module/bthci has the
//! driver). `btd` (module/bt) speaks Bluetooth: this program starts it when an adapter is there, plays the samples it
//! decodes through zd1-audio, and takes the volume, the title and the keys across to the speaker and back.
//!
//!   denon-bt [--name NAME] [--device hw:0,0] [--hci /dev/bthci0] [--dir /data/zd1/bluetooth] [--btd btd] [--usb V:P] [-v]
//!
//! The PIC cuts the socket's power while its source is AirPlay and in standby. Once this speaker has had an adapter
//! (DIR/adapter), denon-linkd hears so every few seconds (`adapter`), and leaves AirPlay's source when nobody plays.
//!
//! A shell and the speaker's page use /run/denon-bt: one line each way, a command or nothing, answered with the status
//! ([`Status`]). `pairing on|off`, `connect`, `disconnect`, `forget`; `pairing on` counts for [`WISH`] while no adapter
//! is there, for the page changes the source first, and ends after [`PAIRING`].

mod clock;
mod state;

pub use clock::Clock;
pub use state::{PAIRING, State, Status, WISH};

#[cfg(target_os = "linux")]
mod run;
#[cfg(target_os = "linux")]
pub use run::main;
#[cfg(not(target_os = "linux"))]
pub fn main() {
    eprintln!("denon-bt: for the speaker (Linux) only");
}
