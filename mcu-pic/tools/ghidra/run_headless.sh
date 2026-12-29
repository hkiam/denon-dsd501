#!/usr/bin/env bash
# Reproducible Ghidra headless disassembly of the Denon DSD-501 PIC24 FW.
# Uses the blacktop/ghidra docker image (no local Ghidra install needed).
#
# Usage:  run_headless.sh <input.hex> <outdir> [DumpScript.py]
# The input hex must be a Microchip-style Intel HEX (see mkhex_microchip.py).
# Language is fixed to PIC-24F:LE:24:default (PIC24FJ256GA106).
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
IN="${1:?input hex}"
OUT="${2:?outdir}"
SCRIPT="${3:-DumpPic24.py}"
IMG="blacktop/ghidra:latest"
LANG_ID="PIC-24F:LE:24:default"

mkdir -p "$OUT"
OUT="$(cd "$OUT" && pwd)"
IN_DIR="$(cd "$(dirname "$IN")" && pwd)"
IN_BASE="$(basename "$IN")"

docker run --rm \
  -v "$IN_DIR":/in:ro \
  -v "$OUT":/out \
  -v "$HERE":/scripts:ro \
  --entrypoint /ghidra/support/analyzeHeadless \
  "$IMG" \
  /tmp proj_dsd501 -deleteProject -overwrite \
  -import "/in/$IN_BASE" \
  -processor "$LANG_ID" \
  -scriptPath /scripts \
  -postScript "$SCRIPT" /out \
  2>&1 | tee "$OUT/headless.log"
