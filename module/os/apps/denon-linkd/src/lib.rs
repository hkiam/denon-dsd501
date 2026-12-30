//! denon-linkd: the MCU link under Linux on the Denon DSD-501, whose stock PIC24 firmware stays: it runs the display,
//! the keys, the amplifiers and the DSP, and takes the module for the stock BridgeCo app. For the receivers it is
//! zd1-linkd (the same socket, the same lines: module/os/README.md); to the PIC it speaks the stock registers.
//!
//! `stock` is the PIC's language, `panel` the part of it Denon's phone app spoke, `cne` the configuration it keeps with
//! us, `core` the logic, `buttons` the keys the module reads (all without I/O, tested on the host against a model of the PIC); `imp` below is the SPI
//! slave, the socket and the settings.

pub mod buttons;
pub mod cne;
pub mod core;
pub mod panel;
pub mod stock;

#[cfg(target_os = "linux")]
mod imp;
#[cfg(target_os = "linux")]
pub use imp::main;
#[cfg(test)]
mod tests;
