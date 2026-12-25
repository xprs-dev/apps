#!/bin/sh
# Play a story on your own computer:  sh tools/play.sh stories/dragon.md [save file]
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
OUT="${TMPDIR:-/tmp}/storycraft_play"
[ "$OUT" -nt "$HERE/play.c" ] && [ "$OUT" -nt "$HERE/../story.c" ] || \
  cc -O1 -Wall -Wextra -I"$HERE/.." "$HERE/play.c" "$HERE/../story.c" -o "$OUT"
exec "$OUT" "$@"
