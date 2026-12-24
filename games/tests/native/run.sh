#!/bin/sh
# Native tests of the Games wapp: the Storycraft engine with the bundled game.
# Not part of the wasm build:  sh tests/native/run.sh
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
SRC="$HERE/../.."
OUT="${TMPDIR:-/tmp}/games_story_test"
cc -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -I"$SRC" \
  "$HERE/test_story.c" "$SRC/story.c" -o "$OUT"
cd "$SRC" && exec "$OUT" stories/cinder.md "$@"
