#!/bin/sh
# The kernel's Bluetooth driver (btsprd_ini.c) packs these text INIs into the blobs it sends to the chip. It reads the
# "[Total Length=N]" header and every "/L=N" field comment, which live in '#' lines. Strip the comments and the driver
# fails at probe: no hci0, and the launcher says "No adapter found". Run this before committing changes to them.
D="${1:-$(dirname "$0")/../br2-external/board/rg-rotate/overlay/lib/firmware/sprd}"
rc=0
for f in "$D"/bt_configure_*.ini; do
	grep -q 'Total Length=[0-9]' "$f" && grep -q '/L=[0-9]' "$f" || { echo "BROKEN: $f has lost its '# ... Total Length=' / '/L=' comment lines" >&2; rc=1; }
done
[ $rc = 0 ] && echo "bt_configure_*.ini annotations present"
exit $rc
