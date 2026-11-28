#!/bin/sh
# Native tests for the Bots wapp (not part of the wasm build):
#   the real main.c against a stand-in host, then the bot SDK (sdk/bot.h)
#   with the template script (template.c).
# Run:  sh tests/native/run.sh
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
SRC="$HERE/../.."
OUT="${TMPDIR:-/tmp}"
cc -O0 -g -I"$SRC" -I"$SRC/../hal" -Wno-attributes -Wall -Wextra \
  "$HERE/test_bots.c" "$SRC/main.c" -o "$OUT/bots_test"
"$OUT/bots_test"
cc -O0 -g -I"$SRC" -I"$SRC/../hal" -I"$SRC/../sdk" -Wno-attributes -Wall -Wextra \
  -Wno-unused-function "$HERE/test_script.c" -o "$OUT/bots_script_test"
"$OUT/bots_script_test"
