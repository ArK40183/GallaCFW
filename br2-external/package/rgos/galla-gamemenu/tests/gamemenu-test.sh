#!/bin/sh
# Off-device test of galla-gamemenu's menu logic and panel renderer (needs gcc and zlib).  usage: tests/gamemenu-test.sh
set -e
here="$(cd "$(dirname "$0")" && pwd)"
tmp="$(mktemp -d)"; trap 'rm -rf "$tmp"' EXIT
${CC:-gcc} -Wall -Wextra -O2 -I"$here/../../galla-ui/src" -o "$tmp/t" "$here/gamemenu-test.c" -lz -lm
"$tmp/t"
