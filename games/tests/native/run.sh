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
cc -O1 -g -Wall -Wextra -Wno-attributes -fsanitize=address,undefined -I"$SRC" -I"$SRC/../hal" \
  "$HERE/test_ui.c" "$SRC/main.c" "$SRC/story.c" "$SRC/nearby.c" "$SRC/nearby_ui.c" "$SRC/game_ui.c" "$SRC/scene.c" \
  -o "$OUT.test_ui" 2>/dev/null
cd "$SRC"
"$OUT.test_ui"
"$OUT.test_nearby"
"$OUT.test_short"
exec "$OUT.test_story" stories/dragon.md "$@"
