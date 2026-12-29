# zd1 → Denon Cocoon DSD-501 (Branch `denon-dsd501`)

Fork von zd1 für den **Denon Cocoon DSD-501** (Modul BridgeCo/SMSC CX870-3B mit DM870, dieselbe SoC-Familie wie im
B&W Zeppelin Air). **Läuft auf dem echten Gerät**, seit 2026-12-29 in den NAND geflasht (App-Partition; startet von dort als Rescue-System, das im RAM läuft); Stand und
offene Punkte in [`README.md`](README.md) und [`denon/README.md`](denon/README.md).

## Strategie
Ersetzt wird nur die Firmware des Netzwerkmoduls. Der PIC24 behält seine Stock-Firmware und fährt SHARC-DSP, Endstufen,
Display und Tasten wie bisher. Das Modul spricht dafür die Sprache dieses PIC, so wie sie sein Code vorgibt, nicht die
des Zeppelin-MCU. Die AVR32-MCU-Firmware und die Register 0xC0–0xD9 entfallen.

## Was gegenüber zd1 geändert ist
| Ort | Änderung |
|---|---|
| `module/os/apps/denon-linkd` | ersetzt `zd1-linkd`: `stock.rs` (Sprache des PIC), `cne.rs` (Konfiguration), `core.rs` (Logik), `imp.rs` (Linux) |
| `module/link` | Betriebsart für einen Host, der alles über Register 0x00 abholt und keine Lücke in einer Antwort verträgt |
| `module/os/apps/zd1-init`, `zd1-sys` | Feature `denon`: kein Selbst-Installieren, Datenpartition nur auf ausdrücklichen Befehl, eigener Name |
| `module/boot` | Feature `denon`: kein Warten auf den zd1-Knock, startet immer das Rescue-System (App-Partition → RAM) statt eines Slots |
| `emu/renode/cr870/DenonPic.cs` | Modell des Stock-PIC, streng: Abweichungen enden mit FAIL |
| `denon/tools` | `mkbcd_denon.py` (flashbare `.bcd`), `emu_boot.py` (Emulatorlauf mit Ergebnis), `stock_play.py` (Original-Firmware als Gegenprobe) |

Bau: `denon/BUILD.md`. Emulator: `denon/EMULATOR.md`. Stand: `denon/README.md`. Entwurf und Belege:
`firmware/stock-dialect-port-design.md`, `firmware/hardware-bringup.md`.
