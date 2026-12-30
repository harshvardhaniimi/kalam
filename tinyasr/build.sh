#!/bin/sh
# Builds Telegram's TinyASR library from upstream/ into build/libtinyasr.a,
# for this machine. The Linux app links it; so do the tests.
set -eu

ROOT="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"

if ! command -v cargo >/dev/null; then
  echo "TinyASR is written in Rust. Install the rust package, then build again." >&2
  exit 1
fi

cd "$ROOT/upstream"
# Ask for the static library alone. Upstream also lists a Rust library, and
# building both turns link-time optimisation off.
CARGO_PROFILE_RELEASE_LTO=fat cargo rustc --quiet --release --offline --features c-api \
  --crate-type staticlib --target-dir "$ROOT/build/cargo"
cp -u "$ROOT/build/cargo/release/libtinyasr.a" "$ROOT/build/libtinyasr.a" 2>/dev/null ||
  cp "$ROOT/build/cargo/release/libtinyasr.a" "$ROOT/build/libtinyasr.a"
