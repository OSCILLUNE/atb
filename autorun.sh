#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
set -u
[ "$(id -u)" -eq 0 ] || exit 0
[ "$(stat -f -c %T /run)" = tmpfs ] || exit 0
stock_sha=$(dd if='/usr/bin/MPC Sample' bs=4096 count=1 2>/dev/null | sha256sum | cut -d' ' -f1)
case "$stock_sha" in
  44507c7a7d3029c411b2e3780ea286ca3e08b7e3ffd7b5047d52f73bf5299d1f|2b1ce171e951c90bf08cf375d7db9065f1782745b07a436bb2d22fdaabba0af0) ;;
  *) exit 0;;
esac
root=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P) || exit 0
selector="$root/sampleboot/sampleselect"
config="$root/sampleboot/selector.cfg"
[ -f "$selector" ] && [ ! -L "$selector" ] && [ -f "$config" ] && [ ! -L "$config" ] || exit 0
stock() { systemctl start ac50.service >/dev/null 2>&1 || true; }
tmp=$(mktemp -d /run/sampleboot.XXXXXX) || exit 0
restore=0
clean() { rm -f "$tmp/menu" "$tmp/selector"; rmdir "$tmp" 2>/dev/null || true; [ "$restore" = 0 ] || stock; }
trap clean EXIT
trap 'exit 0' HUP INT TERM
cp "$selector" "$tmp/selector" && cp "$config" "$tmp/menu" && chmod 700 "$tmp/selector" || exit 0
"$tmp/selector" --validate "$tmp/menu" || exit 0
restore=1
systemctl stop ac50.service >/dev/null 2>&1 || exit 0
rc=0
"$tmp/selector" "$tmp/menu" || rc=$?
case "$rc" in 1|2|3|4|5|6|7|8) ;; *) exit 0;; esac
chosen=$("$tmp/selector" --resolve "$tmp/menu" "$rc" "$root") || exit 0
mode=${chosen%%|*}
target=${chosen#*|}
case "$mode" in
 stock) exit 0;;
 start-stock) systemctl start ac50.service >/dev/null 2>&1 || exit 0;;
 stop-stock) ;;
 *) exit 0;;
esac
[ -f "$target" ] && [ ! -L "$target" ] || exit 0
if sh "$target" && [ "$mode" = start-stock ]; then restore=0; fi
exit 0
