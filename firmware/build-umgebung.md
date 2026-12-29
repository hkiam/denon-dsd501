# Build-Umgebung — Status & was für M4 (Emulator) fehlt

> **Korrektur 2026-12-28:** nix und Renode laufen inzwischen in Docker (`zd1-upstream/denon/BUILD.md`, `denon/EMULATOR.md`); der Abschnitt
> „Fehlt" ist erledigt.
> Maßgeblich ist `firmware/stock-dialect-port-design.md`.

Stand: 2026-12-27, auf diesem Mac (aarch64-darwin) geprüft.

## Vorhanden & verifiziert
- **Rust-Toolchain:** nightly-2026-10-20 (rust-toolchain.toml) **installiert und aktiv**; rustup vorhanden.
- **Host-Crates bauen & testen:** `cargo test -p zd1-link -p zd1-spi` → **26 Tests grün** (inkl.
  `volume_mapping_matches_the_mcu`, `play_icon_split`, `drc_acks`, `spec_agrees_with_the_stock_kind_table`,
  `stock_mcu_drain…`). Die Protokoll-/Stock-Dialekt-Bausteine für den Denon-Port sind damit lauffähig.
- arm-none-eabi-gcc 16.1, clang, mono 6.12, dotnet 10, python3.

## Fehlt für den Voll-Build / Emulator (M4+)
1. **nix** (NICHT installiert) — zd1 baut die Modul-/Linux-/Boot-Images über `nix build .#…` und die Dev-
   Shells (`nix develop .#cross`). Ohne nix kein vollständiges Modul-OS-Image.
   → Installieren: Determinate/Nix (`https://nixos.org/download`), dann `nix develop` im Fork.
2. **Renode** (NICHT installiert) — der Emulator (`emu/zemu`, Renode) zum HW-freien Test von Boot-Stub +
   Link. mono/dotnet sind da (Renode-Basis), aber Renode selbst fehlt.
   → Installieren: `https://github.com/renode/renode` (Release oder via nix), dann `python3 emu/zemu run …`.
3. **Bare-Metal-Boot-Bau-Konflikt:** `cargo boot` scheitert hier an einem PATH-Konflikt
   (Homebrew-Rust `/opt/homebrew/bin/cargo` verdeckt den rustup-Proxy; `-Z`-Flags brauchen Nightly-Cargo,
   und die Mischung wirft „1 nightly option were parsed").
   → Fix: in der Build-Shell den rustup-Proxy vor Homebrew legen
     (`export PATH="$HOME/.cargo/bin:$PATH"`) **oder** `nix develop` nutzen (liefert die exakte Toolchain).
   Danach `cargo boot` (armv5te, build-std) und `nix build .#boot`.

## Empfehlung
Für M4 (Emulator-Bring-up) **nix installieren** — es liefert die exakte, reproduzierbare Toolchain
(LLVM/clang+lld+musl, Rust nightly, Cross-Linker) und den Renode-Pfad, und umgeht den PATH-Konflikt.
Bis dahin ist die **Host-Entwicklung** (Protokoll-/Dialekt-Code in `zd1-spi`/`zd1-link`, Unit-Tests)
voll möglich — hier verifiziert.
