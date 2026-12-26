#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
set -u
[ "$(id -u)" -eq 0 ] || exit 0
[ "$(stat -f -c %T /run)" = tmpfs ] || exit 0
stock_sha=$(dd if='/usr/bin/MPC Sample' bs=4096 count=1 2>/dev/null | sha256sum | cut -d' ' -f1)
case "$stock_sha" in
  # 1.3 is not a supported Antonio + Player target. Leave stock untouched.
  2b1ce171e951c90bf08cf375d7db9065f1782745b07a436bb2d22fdaabba0af0) ATB_FIRMWARE=1.4.0.8 ;;
  *) exit 0;;
esac
root=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P) || exit 0
selector="$root/sampleboot/atb"
config="$root/sampleboot/selector.cfg"
[ -d "$root/sampleboot" ] && [ ! -L "$root/sampleboot" ] && [ -f "$selector" ] && [ ! -L "$selector" ] && [ -f "$config" ] && [ ! -L "$config" ] || exit 0
export ATB_FIRMWARE
export ATB_SD_ROOT="$root"
export ATB_CONFIG_PATH="$config"
settings="$root/sampleboot/atb-settings.conf"
song="$root/sampleboot/antonio.mp3"
stock() { systemctl start ac50.service >/dev/null 2>&1 || true; }
lock=/run/atb-selector.lock
mkdir "$lock" 2>/dev/null || exit 0
tmp=$(mktemp -d /run/sampleboot.XXXXXX) || { rmdir "$lock"; exit 0; }
restore=0
export ATB_AUDIO_JOURNAL="$tmp/speaker-snapshot"
restore_audio() { [ ! -e "$ATB_AUDIO_JOURNAL" ] || { "$tmp/selector" --restore-audio >/dev/null 2>&1 && [ ! -e "$ATB_AUDIO_JOURNAL" ]; }; }
restore_backlight() { [ ! -e "$tmp/backlight-snapshot" ] || { [ -x "$tmp/player" ] && EMUPLER_STATE_DIR="$tmp" "$tmp/player" --restore-backlight >/dev/null 2>&1 && [ ! -e "$tmp/backlight-snapshot" ]; }; }
clean() {
 audio_ok=1; backlight_ok=1
 restore_audio || { audio_ok=0; printf 'ATB speaker restore failed; recovery snapshot retained\n' >&2; }
 restore_backlight || { backlight_ok=0; printf 'ATB backlight restore failed; recovery snapshot retained\n' >&2; }
 rm -f "$tmp/menu" "$tmp/resume" "$tmp/player-vis" "$tmp/diagnostics"
 [ "$audio_ok" = 0 ] || rm -f "$tmp/selector"
 [ "$backlight_ok" = 0 ] || rm -f "$tmp/player"
 rmdir "$tmp" 2>/dev/null || true
 [ "$restore" = 0 ] || stock; rmdir "$lock" 2>/dev/null || true
}
trap clean EXIT
trap 'exit 0' HUP INT TERM
cp "$selector" "$tmp/selector" && cp "$config" "$tmp/menu" && chmod 700 "$tmp/selector" || exit 0
"$tmp/selector" --validate "$tmp/menu" || exit 0
export ATB_RESUME_PATH="$tmp/resume"
ATB_PLAYER_AVAILABLE=0
player="$root/sampleboot/atb-player"
if [ -f "$player" ] && [ ! -L "$player" ]; then
 if cp "$player" "$tmp/player" && chmod 700 "$tmp/player"; then ATB_PLAYER_AVAILABLE=1; fi
fi
export ATB_PLAYER_AVAILABLE
restore=1
systemctl stop ac50.service >/dev/null 2>&1 || exit 0
rc=0
# Bound retained diagnostics to 64 KiB per invocation, never block a child
# once that limit is reached. The FIFO consumer drains remaining output.
log=$(mktemp /run/atb-diagnostic.XXXXXX) || exit 0
mv -f "$log" /run/atb-last.log || { rm -f "$log"; exit 0; }
logpipe="$tmp/diagnostics"
mkfifo "$logpipe" || exit 0
logdrain() {
  used=$(wc -c </run/atb-last.log) || used=65536
  remaining=$((65536-used))
  if [ "$remaining" -gt 0 ]; then head -c "$remaining" >> /run/atb-last.log; fi
  cat >/dev/null
}
run_logged() {
  logdrain < "$logpipe" &
  drain_pid=$!
  logged_rc=0
  "$@" 2>"$logpipe" || logged_rc=$?
  wait "$drain_pid" || true
  return "$logged_rc"
}
logline() { printf '%s\n' "$*" | logdrain; }
while :; do
 rc=0
 run_logged "$tmp/selector" "$tmp/menu" "$settings" "$song" || rc=$?
 logline "ATB wrapper rc=$rc"
 if ! restore_audio; then logline "ATB speaker restore failed before handoff"; rc=64; break; fi
 [ "$rc" = 66 ] || break
 [ "$ATB_PLAYER_AVAILABLE" = 1 ] && [ -f "$tmp/resume" ] && [ ! -L "$tmp/resume" ] || exit 0
 IFS=" " read -r skin show selected < "$tmp/resume" || exit 0
 case "$skin" in [0-9]|1[0-7]) ;; *) exit 0;; esac
 case "$show" in 0|1) ;; *) exit 0;; esac
 case "$selected" in [0-9]|[12][0-9]|3[01]) ;; *) exit 0;; esac
 unset ATB_PLAYER_FAILED
 child=0
 report=$(run_logged env EMUPLER_STATE_DIR="$tmp" EMUPLER_THEME="$skin" EMUPLER_REPORT_SKIN=1 EMUPLER_HYBRID_SOUND=0 EMUPLER_AUDIO_BUFFER=0 "$tmp/player" --player "$root") || child=$?
 if [ "$child" = 0 ]; then
  case "$report" in
   skin=[0-9]|skin=1[0-7])
    next=$(mktemp "$tmp/resume-next.XXXXXX") || exit 0
    printf '%s %s %s\n' "${report#skin=}" "$show" "$selected" > "$next" && mv -f "$next" "$tmp/resume" || { rm -f "$next"; exit 0; }
    ;;
  esac
 fi
 if ! restore_audio; then logline "ATB speaker restore failed after Player"; rc=64; break; fi
 if ! restore_backlight; then logline "ATB backlight restore failed after Player"; rc=64; break; fi
 logline "ATB Player rc=$child"
 if [ "$child" = 65 ]; then rc=65; break; fi
 if [ "$child" != 0 ]; then ATB_PLAYER_FAILED=1; export ATB_PLAYER_FAILED; fi
done
cat /run/atb-last.log >&2
if [ "$rc" = 65 ]; then
  # Only the dedicated rear-key confirmation path returns this reserved code.
  if systemctl --no-block poweroff >/dev/null 2>&1; then restore=0; fi
  exit 0
fi
[ "$rc" -ge 1 ] && [ "$rc" -le 32 ] || exit 0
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
