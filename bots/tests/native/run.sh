#!/bin/sh
# Native tests for the Bots wapp (not part of the wasm build):
#   the real main.c against a stand-in host, then the bot SDK (sdk/bot.h)
#   with the hello template, then every template compiled.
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
cc -O0 -g -I"$SRC" -I"$SRC/../hal" -I"$SRC/../sdk" -Wno-attributes -Wall -Wextra \
  -Wno-unused-function "$HERE/test_groups.c" -o "$OUT/bots_groups_test"
"$OUT/bots_groups_test"
# Every template compiles (it is what a person starts from).
for t in hello echo watch digest chat guard; do
  cc -c -I"$SRC/../hal" -Wno-attributes -Wall -Wextra -Werror -Wno-unused-function \
    "$SRC/t_$t.c" -o "$OUT/bots_t_$t.o"
done
echo "templates compile"
# Every Insert example compiles where it is meant to go (tools/snippets.py).
cc -c -I"$SRC/../hal" -Wno-attributes -Wall -Wextra -Werror -Wno-unused-function \
  -Wno-unused-variable -Wno-unused-but-set-variable -Wno-unused-parameter "$HERE/snippets_all.c" \
  -o "$OUT/bots_snippets.o"
echo "snippets compile"
