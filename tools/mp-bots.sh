#!/bin/sh
# mp-: the dedicated server and PC bots, together on this machine, over
# real sockets (docs/multiplayer.md). Build first:  make -C server
#
#   sh tools/mp-bots.sh [WORK_DIR] [PORT]
#
# Bots join, walk, dig, fill a chest, light a lamp and chat, and check they saw each
# other (a far one must hear nothing); then a kick, a rift lit and crossed
# (und-: below again after the restart), an edit kept over a
# restart, and a ban kept over a restart; then a second server behind a
# fake playit tunnel (PROXY v2 from two fake addresses); then the v0.4.0
# picks' checks on a third server (MP-1 pvp = on, MP-2 commands, MP-3 sleep, MP-5 claims, UI-1 waypoints). Prints
# bytes a second idle and walking. Every step is bounded: the whole run is about a minute and a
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

# 1b. MP-1: fighting other players is off unless server.cfg says pvp = on
timeout 30 "$BOT" --port "$P" pvp 41 off > "$W/pvp.log" 2>&1
check $? "pvp off by default: a bot's hit on another hurts nothing"
sed -n 's/^bsbot: /      /p' "$W/pvp.log"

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

# 5. behind a tunnel (playit.gg): proxy_protocol = on, bots send a PROXY v2
# header from fake addresses. They are different players at different
# addresses; banning one by name does not touch the other.
T=$((P + 10))
mkdir -p "$W/tworld"
printf 'seed = 0\nproxy_protocol = on\n' > "$W/tworld/server.cfg"
"$SRV" --dir "$W/tworld" --port "$T" --for 100 >> "$W/tunnel.log" 2>&1 &
SPID=$!
i=0
until "$SRV" --port "$T" --admin p > /dev/null 2>&1; do
    i=$((i + 1))
    [ $i -ge 50 ] && { echo "FAIL  tunnel server did not start"; FAIL=1; break; }
    sleep 0.2
done
tadmin() { "$SRV" --port "$T" --admin "$1"; }
ton() {
    i=0
    until tadmin p | grep -q " $1 "; do
        i=$((i + 1))
        [ $i -ge 50 ] && return 1
        sleep 0.2
    done
}
timeout 40 "$BOT" --port "$T" --proxy 1.2.3.4 hold 31 TUNA 12 > "$W/tuna.log" 2>&1 &
H1=$!
timeout 40 "$BOT" --port "$T" --proxy 5.6.7.8 hold 32 TUNB 12 > "$W/tunb.log" 2>&1 &
H2=$!
ton TUNA && ton TUNB
check $? "two tunnel bots join"
tadmin d | sed "/^LOG/q" > "$W/tplayers.txt"
grep " TUNA " "$W/tplayers.txt" | grep -q "1\.2\.3\.4"
check $? "tunnel bot A is shown at its own address 1.2.3.4"
grep " TUNB " "$W/tplayers.txt" | grep -q "5\.6\.7\.8"
check $? "tunnel bot B is shown at its own address 5.6.7.8"
grep -q "127\.0\.0\.1" "$W/tplayers.txt"
[ $? -ne 0 ]
check $? "neither is shown as the tunnel's 127.0.0.1"
tadmin "b TUNA" > /dev/null
wait $H1
check $? "banned tunnel bot is told and its socket closed"
timeout 30 "$BOT" --port "$T" --proxy 1.2.3.4 reject 33 TUNC >> "$W/tuna.log" 2>&1
check $? "a new id from the banned fake address is turned away"
tadmin p | grep -q " TUNB "
check $? "the other tunnel bot (another address) is still playing"
wait $H2
timeout 30 "$BOT" --port "$T" --proxy 5.6.7.8 hold 34 TUND 1 >> "$W/tunb.log" 2>&1
[ $? -eq 3 ]
check $? "a new bot from the other fake address still joins"
tadmin q > /dev/null 2>&1
wait "$SPID"

# 6. the v0.4.0 picks on a server of their own: MP-1 pvp = on
V=$((P + 20))
mkdir -p "$W/vworld"
printf 'seed = 0\npvp = on\nsleep = 100\n' > "$W/vworld/server.cfg"
"$SRV" --dir "$W/vworld" --port "$V" --for 60 >> "$W/vserver.log" 2>&1 &
SPID=$!
i=0
until "$SRV" --port "$V" --admin p > /dev/null 2>&1; do
    i=$((i + 1))
    [ $i -ge 50 ] && { echo "FAIL  pvp server did not start"; FAIL=1; break; }
    sleep 0.2
done
vadmin() { "$SRV" --port "$V" --admin "$1"; }
timeout 30 "$BOT" --port "$V" pvp 43 on >> "$W/pvp.log" 2>&1
check $? "pvp = on: a bot's hit on another hurts it"
tail -1 "$W/pvp.log" | sed -n 's/^bsbot: /      /p'

# MP-2: a command from a player who is no admin is refused; once the
# console's O makes the bot an admin, its !NIGHT makes it night
timeout 30 "$BOT" --port "$V" cmd 45 no > "$W/cmd.log" 2>&1
check $? "!WHO answers; !NIGHT from a player who is no admin is refused"
sed -n 's/^bsbot: /      /p' "$W/cmd.log"
timeout 30 "$BOT" --port "$V" cmd 47 op >> "$W/cmd.log" 2>&1 &
H=$!
i=0
until vadmin p | grep -q " CMDA "; do
    i=$((i + 1))
    [ $i -ge 50 ] && break
    sleep 0.05
done
vadmin "o CMDA" > /dev/null
wait $H
check $? "console O CMDA makes an admin: its !NIGHT makes it night"
tail -1 "$W/cmd.log" | sed -n 's/^bsbot: /      /p'

# MP-3 (sleep = 100): one of two in bed is told, both sleep the night
timeout 30 "$BOT" --port "$V" sleep 47 > "$W/sleep.log" 2>&1
check $? "one of two in bed is told to all; both in bed sleep the night"
sed -n 's/^bsbot: /      /p' "$W/sleep.log"

# MP-5: a claimed chunk refuses another player's edit
timeout 30 "$BOT" --port "$V" claim 61 > "$W/claim.log" 2>&1
check $? "a claimed chunk refuses another player's dig, and says whose it is"
sed -n 's/^bsbot: /      /p' "$W/claim.log"

# UI-1: a waypoint shared is told to the others; one kept private is not
timeout 30 "$BOT" --port "$V" mark 63 > "$W/mark.log" 2>&1
check $? "a waypoint for everyone is told to the other player, a private one is not"
sed -n 's/^bsbot: /      /p' "$W/mark.log"
vadmin q > /dev/null 2>&1
wait "$SPID"

if [ $FAIL -eq 0 ]; then echo "mp-bots: PASS"; else echo "mp-bots: FAIL (logs in $W)"; fi
exit $FAIL
