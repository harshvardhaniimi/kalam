#!/bin/bash
# Rebuilds macos/CTinyASR.xcframework, the library the Mac app links, from
# upstream/. The result is committed, so building Kalam takes no Rust; run this
# only after update.py. Needs Rust from https://rustup.rs. It gives the same
# bytes on any Mac or Linux machine, and CI checks that they match the source.

set -euo pipefail

cd "$(dirname "${BASH_SOURCE[0]}")"
RUST_VERSION="1.100.1"
TARGET="aarch64-apple-darwin"
FRAMEWORK="macos/CTinyASR.xcframework"
SLICE="${FRAMEWORK}/macos-arm64"

rustup toolchain install "$RUST_VERSION" --profile minimal --component llvm-tools --target "$TARGET" >/dev/null
export RUSTUP_TOOLCHAIN="$RUST_VERSION"
export MACOSX_DEPLOYMENT_TARGET="14.0"
export CARGO_PROFILE_RELEASE_LTO="fat"
export RUSTFLAGS="--remap-path-prefix=$PWD/upstream=tinyasr"

(cd upstream && cargo rustc --release --offline --features c-api --crate-type staticlib \
    --target "$TARGET" --target-dir ../build/macos)

rm -rf "$FRAMEWORK"
mkdir -p "$SLICE/Headers"
STRIP="$(dirname "$(rustc --print target-libdir)" | xargs dirname)/$(rustc -vV | sed -n 's/^host: //p')/bin/llvm-strip"
"$STRIP" --strip-debug --enable-deterministic-archives \
    "build/macos/$TARGET/release/libtinyasr.a" -o "$SLICE/libtinyasr.a"
cp upstream/include/tinyasr.h upstream/include/tinylid.h "$SLICE/Headers/"
cp upstream/LICENSE "$FRAMEWORK/LICENSE"

cat > "$SLICE/Headers/module.modulemap" <<'MAP'
module CTinyASR {
    header "tinyasr.h"
    header "tinylid.h"
    export *
}
MAP

cat > "$FRAMEWORK/Info.plist" <<'PLIST'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
    <key>AvailableLibraries</key>
    <array>
        <dict>
            <key>BinaryPath</key>
            <string>libtinyasr.a</string>
            <key>HeadersPath</key>
            <string>Headers</string>
            <key>LibraryIdentifier</key>
            <string>macos-arm64</string>
            <key>LibraryPath</key>
            <string>libtinyasr.a</string>
            <key>SupportedArchitectures</key>
            <array>
                <string>arm64</string>
            </array>
            <key>SupportedPlatform</key>
            <string>macos</string>
        </dict>
    </array>
    <key>CFBundlePackageType</key>
    <string>XFWK</string>
    <key>XCFrameworkFormatVersion</key>
    <string>1.0</string>
</dict>
</plist>
PLIST

echo "Built tinyasr/$FRAMEWORK"
