#!/bin/bash
# Checks that a built CopyCan starts, records copies and saves them. It uses the real clipboard.
#
#   tests/macos.sh ./copycan
set -u
BIN=$(realpath "${1:?usage: tests/macos.sh BINARY}")
W=$(mktemp -d); F=$W/.clipboard_history.txt
export LANG=en_US.UTF-8
HOME=$W "$BIN" 2>"$W/err" & PID=$!
sleep 4
printf 'first' | pbcopy; sleep 2
printf 'second é' | pbcopy; sleep 2
fail=0
kill -0 $PID 2>/dev/null || { echo "FAIL it is not running"; fail=1; }
echo "stderr:"; cat "$W/err"
if [ "$(sed -n 3p "$F")" = "second é" ] && [ "$(sed -n 6p "$F")" = "first" ]; then
    echo "ok   both copies saved"
else
    echo "FAIL history file:"; cat "$F"; fail=1
fi
kill $PID
exit $fail
