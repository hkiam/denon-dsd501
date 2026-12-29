# protocol: the MCU's two links, one definition each; and what both sides share

Two `no_std` crates, one per link. Everything that speaks a link is built from its crate: Rust uses the crate
directly.
The host link also travels over the network (`docs/protocol/net.md`: its `net` module has that link's constants, the
key file both ends keep, and the records). Beside them, two crates every side's Rust shares, so that nothing is
written twice: `release/` (`zd1-release`: the files a release is made of: the signed system update, the MCU's app as
a B&W `.dmb`, the firmware's identification block, the Lightning model's `.fw`, a slot's stamp) and `text/`
(`zd1-text`, no dependencies: hex, a key's short name, a UTC date, a string cut to a field's bytes).

| Crate | Link | Rust that uses it | Generated (`gen/`) |
|---|---|---|---|
| `spi/` (`zd1-spi`) | the MCU <-> the network module, SPI registers | `module/link` (on it `module/boot`, `zd1-linkd`) | `docs/protocol/registers.md` |
| `host/` (`zd1-hostlink`) | a computer <-> the MCU over USB, or over the network through our OS (the host link) | our OS's `zd1-netd`, `zd1-linkd`, `zd1-settings` | `docs/protocol/host.md`, `host/spec.lock` |

## spi/
| `src/` | |
|---|---|
| `spec.rs` | the registers (number, F/V kind, who reads / writes / notifies, payload, evidence) as a `registers!` table; DRC codes and their acks (`codes!`); the protocol's named values in groups (`consts!`: the wire's bytes, status, volume, the play XML's pattern and icons, receivers, boot slots, the native protocol). Checked against the stock MCU firmware's own kind table |
| `framing.rs` | the wire format: every byte stuffed (headers too), idle 0xFF, the module's request parser and reply encoders, the MCU's request encoders and reply parser |
| `codec.rs` | payloads: volume (attenuation <-> the MCU's 72 steps <-> %), play-state XML and its matcher, the configuration channel, network status |
| `xmodem.rs` | XModem over 0x2C / 0x2D: CRC-16/XMODEM, a block built and checked (128 bytes to the MCU's bootloader, 1024 to BL2); its bytes are the spec's `xmodem` group |

## host/
`src/lib.rs` is the spec: the transport (control transfers to a vendor interface; its header comment says why), the
protocol version, and two declarations, `enums! { ... }` and `messages! { ... }` (`src/macros.rs`). Each item is written
once, with its `///` doc, and the declaration makes both:
- the Rust types: an enum per enum (`Source::Usb`, with `Unlisted(u8)` for a newer peer's value), a struct per message
  under `msg` (`msg::Select { source, player }`), requests tied to their replies (`codec::Request`);
- the table `ENUMS` / `MESSAGES` (ids, fields and their types and maximums, gated, timeouts, docs) that `gen` makes the
  reference from, and that the codec reads.

`src/codec.rs` is the codec, table-driven: the one encoder and decoder on the computer's side. The typed messages go
through it (`codec::encode_msg`, `Typed::from_msg`).

Values the two links share (the boot stub's slot, the receiver with the speaker) are the SPI spec's; the host spec
refers to them.

## Generated (`gen/`, zd1-protogen)
```
cargo run --manifest-path protocol/gen/Cargo.toml             # rewrite the generated files
cargo run --manifest-path protocol/gen/Cargo.toml -- --check  # fail if one is stale
```
(any host Rust compiler; `nix develop` has it). `nix flake check` runs the crates' tests and `--check`
(`checks.host-tests`).

| Output | |
|---|---|
| `docs/protocol/registers.md` | the register and DRC reference |
| `docs/protocol/host.md` | the host link's reference |
| `protocol/host/spec.lock` | every message and field the host link has had: what `gen` checks compatibility against |

## Tests
`cargo test -p zd1-spi -p zd1-hostlink -p zd1-link`: the SPI spec against the stock kind table, framing round trips,
codecs; the host link's spec is consistent (ids, replies, sizes, enums), every message's type matches its table entry,
the codec's compatibility rules; `module/link`'s behaviour, including the stock MCU's drain replayed with the stock
read kinds (every notification once, no loop).

## Zero cost (the SPI protocol, measured against the hand-written code before the crate)
- **Rust: one sink type per program.** The encoders are generic over `framing::Sink`; every closure is a type of its
  own, so closures at several call sites would compile the encoders several times. `module/link` writes into one
  `Tx` buffer type everywhere, and replies are encoded straight from where the data is (no staging copies).
- **`stuff()` is `#[inline(never)]`**: one shared copy, called from every encoder; at `opt-level = "s"` an inlined
  copy per encoder loop is bigger than the call. Branches pick a data source and share one encoder call site.
- Result: the bare-metal images (`module/boot`) are 84 bytes smaller than before; zd1-linkd is unchanged.

## Changing a protocol
SPI: edit `spi/src/spec.rs` (with the evidence; a new value goes into a `consts!` group), regenerate,
run the tests; try it end to end in the emulator with
both sides ours (`python3 emu/zemu run --denon-pic`), then on the unit.

The host link only grows (`docs/protocol/host.md`, Compatibility): new requests with new ids, new fields at the end
of a message, nothing reused or retyped. Add it to `host/src/lib.rs`, regenerate: `host/spec.lock` records every
message and field there has been, and `gen` refuses a change that breaks the rules (a real break: bump `VERSION`,
run `gen -- --break`; the tools refuse firmware with another version). Mark a request `gated` if it changes the
speaker or reads its RAM, `net` if a paired client may send it over the network (`docs/protocol/net.md`), `[module]`
if our OS answers it itself.
