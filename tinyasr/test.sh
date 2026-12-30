#!/bin/sh
# Tests the engine on real speech. The first run downloads two language packs
# (about 70 MB) into build/packs.
set -eu

ROOT="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
PACKS="$ROOT/build/packs"
TEST="$ROOT/build/engine_test"

"$ROOT/build.sh"
mkdir -p "$PACKS"
${CC:-cc} -std=c11 -D_DEFAULT_SOURCE -O1 -g -Wall -Wextra -Werror ${SANITIZE:+-fsanitize=$SANITIZE} \
  -I"$ROOT/kalam/include" -I"$ROOT/upstream/include" \
  "$ROOT"/tests/engine_test.c "$ROOT"/kalam/*.c "$ROOT/build/libtinyasr.a" -lz -lpthread -lm -o "$TEST"

"$TEST" --files hi-mr-ur en-ru-uk | while read -r name address checksum; do
  [ -f "$PACKS/$name" ] && continue
  curl -fsSL --retry 5 --retry-delay 5 -o "$PACKS/$name.gz" "$address"
  echo "$checksum  $PACKS/$name.gz" | { sha256sum -c - 2>/dev/null || shasum -a 256 -c -; }
  "$TEST" --unpack "$PACKS/$name.gz" "$PACKS" "$name"
  rm "${PACKS:?}/${name:?}.gz"
done

"$TEST" "$PACKS" "$ROOT/tests"
