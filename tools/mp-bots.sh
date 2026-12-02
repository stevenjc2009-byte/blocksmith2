#!/bin/sh
# mp-: the dedicated server and PC bots, together on this machine, over
# real sockets (docs/multiplayer.md). Build first:  make -C server
#
#   sh tools/mp-bots.sh [WORK_DIR] [PORT]
#
# Bots join, walk, dig, fill a chest, light a lamp and chat, and check they saw each
# other (a far one must hear nothing); then a kick, a rift lit and crossed
# (und-: below again after the restart), an edit kept over a
# restart, and a ban kept over a restart. Prints bytes a second idle and
# walking. Every step is bounded: the whole run is about a minute and a
# half. Exit 0 only if every check held.

cd "$(dirname "$0")/.." || exit 2
B=server/build
X=""
[ -f "$B/bs2server.exe" ] && X=.exe
SRV="$B/bs2server$X"
BOT="$B/bsbot$X"
W=${1:-build-host/mp-bots}
P=${2:-25590}
[ -x "$SRV" ] && [ -x "$BOT" ] || { echo "mp-bots: build first: make -C server"; exit 2; }
rm -rf "$W"
mkdir -p "$W/world"
echo "seed = 0" > "$W/world/server.cfg" # the same land every run: bytes/s compare
FAIL=0
SPID=""

check() { # exit-code what
    if [ "$1" -eq 0 ]; then echo "ok    $2"; else echo "FAIL  $2 (exit $1)"; FAIL=1; fi
}

admin() {
    "$SRV" --port "$P" --admin "$1"
}

start() {
    "$SRV" --dir "$W/world" --port "$P" --for 150 >> "$W/server.log" 2>&1 &
    SPID=$!
    i=0
    until admin p > /dev/null 2>&1; do
        i=$((i + 1))
        [ $i -ge 50 ] && { echo "FAIL  server did not start"; FAIL=1; return 1; }
        sleep 0.2
    done
}

stop() {
    admin q > /dev/null 2>&1
    wait "$SPID"
}

# until NAME is on the players list (up to 10 s)
on() {
    i=0
    until admin p | grep -q " $1 "; do
        i=$((i + 1))
        [ $i -ge 50 ] && return 1
        sleep 0.2
    done
}

start || exit 1

# 1. three bots near each other and one far off
timeout 60 "$BOT" --port "$P" play 3 12 far > "$W/play.log" 2>&1
check $? "bots play together: moves, digs, chest, lamp, chat seen; far bot told nothing"
sed -n 's/^bsbot: /      /p' "$W/play.log"
KEPT=$(sed -n 's/^KEPT //p' "$W/play.log")

# 2. a kick closes the player's socket
timeout 30 "$BOT" --port "$P" hold 20 KICKME 25 > "$W/kick.log" 2>&1 &
H=$!
on KICKME && admin "k KICKME" > /dev/null
wait $H
check $? "kicked bot is told and its socket closed"
admin p | grep -q KICKME
[ $? -ne 0 ]
check $? "kicked bot is off the players list"

# 2b. und-: a bot lights a rift and stands in it: the server takes it below
timeout 30 "$BOT" --port "$P" rift 23 DELVER > "$W/rift.log" 2>&1
check $? "bot lights a rift and is taken below after 3 s"
sed -n 's/^bsbot: /      /p' "$W/rift.log"

# 3. the chest a bot put down is still there after a restart
stop
start || exit 1
# shellcheck disable=SC2086
timeout 30 "$BOT" --port "$P" check 21 $KEPT > "$W/kept.log" 2>&1
check $? "edit kept over a restart ($KEPT)"
timeout 30 "$BOT" --port "$P" below 23 DELVER >> "$W/rift.log" 2>&1
check $? "bot below joins below again after a restart"

# 4. a ban: kicked now, turned away, still turned away after a restart
timeout 30 "$BOT" --port "$P" hold 22 BANME 25 > "$W/ban.log" 2>&1 &
H=$!
on BANME && admin "b BANME" > /dev/null
wait $H
check $? "banned bot is told and its socket closed"
timeout 30 "$BOT" --port "$P" reject 22 BANME >> "$W/ban.log" 2>&1
check $? "banned bot cannot rejoin"
stop
start || exit 1
timeout 30 "$BOT" --port "$P" reject 22 BANME >> "$W/ban.log" 2>&1
check $? "banned bot still cannot rejoin after a restart"
admin "u 0" > /dev/null
timeout 30 "$BOT" --port "$P" hold 22 BANME 1 >> "$W/ban.log" 2>&1
[ $? -eq 3 ]
check $? "unbanned bot joins again"
stop

if [ $FAIL -eq 0 ]; then echo "mp-bots: PASS"; else echo "mp-bots: FAIL (logs in $W)"; fi
exit $FAIL
