#!/bin/sh
# Native tests for the Emails wapp: the whole module against a stand-in host,
# with hal_db on zx, the host's database engine (sdk/hal_db_zx.c). Not part
# of the wasm build; run:
#   sh tests/native/run.sh          (DART=/path/to/dart if not on PATH)
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
SRC="$HERE/../.."
SDK="$SRC/../sdk"
. "$SDK/zxdb_env.sh"
OUT="${TMPDIR:-/tmp}/emails_native_test"
ZXDB_ROOT="${TMPDIR:-/tmp}/emails_native_db"
rm -rf "$ZXDB_ROOT"
export ZXDB_ROOT
${CC:-cc} -O0 -g -fsanitize=address,undefined -I"$SRC" -I"$SRC/../hal" -I"$SDK" \
  -Wno-attributes -Wall -Wextra \
  "$HERE/test_emails.c" "$SDK/hal_db_zx.c" "$SRC/main.c" -o "$OUT"
exec "$OUT"
