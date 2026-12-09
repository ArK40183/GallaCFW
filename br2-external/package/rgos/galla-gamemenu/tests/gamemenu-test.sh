#!/bin/sh
# Off-device test of galla-gamemenu's Menu-tap logic (needs gcc).  usage: tests/gamemenu-test.sh
set -e
here="$(cd "$(dirname "$0")" && pwd)"
tmp="$(mktemp -d)"; trap 'rm -rf "$tmp"' EXIT
${CC:-gcc} -Wall -Wextra -O2 -o "$tmp/t" "$here/gamemenu-test.c"
"$tmp/t"
