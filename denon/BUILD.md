# Denon-Image bauen (Nix in Docker)

```bash
docker volume create nix-denon-store        # einmalig: der /nix-Store bleibt erhalten

# neue Dateien vorher mit `git add` bekannt machen, sonst sieht nix sie nicht
denon/docker/nix-build.sh 'nix build .#packages.aarch64-linux.os-image-denon -o emu/img/os-denon'

# die Ergebnisse sind Links in den Store des Containers: herauskopieren
denon/docker/nix-build.sh 'mkdir -p emu/img/denon-new && cp -fL emu/img/os-denon/*.bin emu/img/denon-new/'
```

`os-image-denon` enthält alles Denon-Eigene (Boot-Stub mit Feature `denon`, `denon-linkd` statt `zd1-linkd`) und lässt
die AVR32-Firmware weg.

## Flashbare Datei
```bash
python3 -I denon/tools/mkbcd_denon.py --selftest
python3 -I denon/tools/mkbcd_denon.py emu/img/denon-new/payload.bin emu/img/denon-new/denon_os.bcd
python3 tools/zeppelin bcd emu/img/denon-new/denon_os.bcd      # hcrc_ok und alle drei Sektionen ok
```

> **Nur `denon_os.bcd` gehört auf den Denon.** `os.bcd`, `os-debug.bcd` und `os-zd1l.bcd` aus demselben Bau tragen den
> Preloader und die Konfiguration von B&W.

`mkbcd_denon.py` übernimmt CnE und Ressourcen unverändert aus dem NAND-Dump (`../backup/firmware`). Die Datei enthält
damit Daten des Geräts: nicht weitergeben. Ältere `denon_os.bcd` (Modell 0x69, zwei leere Sektionen) nicht verwenden.

## Tests ohne Image
```bash
export PATH="$HOME/.cargo/bin:$PATH"
cargo test -p denon-linkd -p zd1-link -p zd1-spi
```
