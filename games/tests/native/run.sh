#!/bin/sh
# Native tests of the Games wapp: the Storycraft engine with the bundled games.
# Not part of the wasm build:  sh tests/native/run.sh
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
SRC="$HERE/../.."
OUT="${TMPDIR:-/tmp}/games_story_test"
for t in test_short test_story; do
  cc -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -I"$SRC" \
    "$HERE/$t.c" "$SRC/story.c" -o "$OUT.$t"
done
cc -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -I"$SRC" \
  "$HERE/test_nearby.c" -o "$OUT.test_nearby"
cd "$SRC"
"$OUT.test_nearby"
"$OUT.test_short"
exec "$OUT.test_story" stories/cinder.md "$@"
