# Denon-spezifische Blobs (aus dem eigenen Geräte-Dump extrahiert)

| Datei | Herkunft | Zweck |
|---|---|---|
| `denon_preloader.bin` | `backup/firmware/fw-app-0x240000.bin`, Boot-Header +0x40, 0x1F68 B, sha256 `613f1d6f9690…` | DM870-Stage-1 (SDRAM/Clock/NAND-Init) der DSD-501. **≠ B&W** → für unser Custom-`.bcd` als Stage1 statt `blobs/dm870/preloader.bin`. |

Der NAND-Dump selbst (PersParam/CnE/MAC = Secrets) liegt im Companion-Repo unter `backup/` (gitignored).
