#!/bin/sh
# Nix builder in Docker for the Denon port: pinned flake inputs, persistent /nix store volume, repo mounted at
# its real path. First run downloads the cross toolchain (LLVM/clang+lld+musl, Rust nightly) into the volume.
#   denon/docker/nix-build.sh 'nix develop .#cross --command sh -c "cargo boot --features denon"'
#   denon/docker/nix-build.sh 'nix build .#packages.aarch64-linux.os-image -o emu/img/os'
set -e
REPO="$(git -C "$(dirname "$0")" rev-parse --show-toplevel)"
exec docker run --rm -i \
  -v nix-denon-store:/nix \
  -v "$REPO:$REPO" -w "$REPO" \
  -e NIX_CONFIG="experimental-features = nix-command flakes
max-jobs = auto" \
  nixos/nix:latest sh -c "$*"
