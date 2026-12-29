#!/bin/bash
# Drives a built CopyCan like a user would. It takes over the clipboard and the keyboard, so run
# it on a private display:
#
#   xvfb-run -a tests/linux.sh ./copycan
#
# Needs xvfb, openbox, xclip and xdotool. SHOT=menu.png also saves a picture of the open menu.
set -u
BIN=$(realpath "${1:?usage: tests/linux.sh BINARY}")
W=$(mktemp -d); export HOME=$W; F=$W/.clipboard_history.txt
fail=0; ok() { if [ "$2" = "$3" ]; then echo "ok   $1"; else echo "FAIL $1: got [$2] want [$3]"; fail=1; fi; }
openbox >/dev/null 2>&1 & WM=$!
sleep 1
"$BIN" 2>"$W/err" & PID=$!
sleep 1.5
put() { printf '%s' "$1" | xclip -selection clipboard >/dev/null 2>&1; sleep 0.5; }
put "first"; put $'second\nline é 📋'; put "third"
ok "three saved" "$(grep -c . "$F")" "10"
ok "file mode" "$(stat -c %a "$F")" "600"
"$BIN" 2>"$W/err2"; ok "second copy exits" "$?" "0"; ok "second copy says why" "$(cat "$W/err2")" "copycan: already running"
xdotool mousemove 300 200 key ctrl+shift+v; sleep 0.8
[ -n "${SHOT:-}" ] && import -window root "$SHOT" 2>/dev/null
# label and separator are skipped: Down goes to 1, 2, 3
xdotool key Down Down Down; sleep 0.2; xdotool key Return; sleep 0.8
ok "picked goes to clipboard" "$(timeout 3 xclip -selection clipboard -o)" "first"
ok "picked goes first" "$(sed -n 3p "$F")" "first"
xdotool key ctrl+shift+v; sleep 0.6; xdotool key Up Up; sleep 0.2; xdotool key Return; sleep 0.6
ok "clear empties the file" "$(stat -c %s "$F")" "0"
xdotool key ctrl+shift+v; sleep 0.6; xdotool key Up; sleep 0.2; xdotool key Return; sleep 1
if kill -0 $PID 2>/dev/null; then echo "FAIL quit"; fail=1; kill $PID; else wait $PID; ok "quit exit code" "$?" "0"; fi
"$BIN" 2>>"$W/err" & PID=$!; sleep 1.5; put "after restart"; kill -TERM $PID; sleep 0.7
if kill -0 $PID 2>/dev/null; then echo "FAIL sigterm"; fail=1; kill -9 $PID; else echo "ok   sigterm"; fi
ok "saved after restart" "$(sed -n 3p "$F")" "after restart"
echo "stderr:"; cat "$W/err"; kill $WM; exit $fail
