#!/bin/sh
# mp-: put the Blocksmith 2 dedicated server on a Debian 12 or 13 box (a
# Proxmox VM or container), as root, from a copy of the game's code:
#
#   sh server/deploy/install.sh
#
# Builds bs2server, makes the users bs2 (runs the server) and bs2console
# (tty1 logs in as it and shows the server's console screen), keeps the
# world in /var/lib/bs2server/world, and starts the service. Running it
# again updates the program and keeps the world, its settings and bans.
# It does not touch the router or any firewall: see docs/multiplayer.md.
set -eu

[ "$(id -u)" -eq 0 ] || { echo "install.sh: run it as root"; exit 1; }
[ -f /etc/debian_version ] || { echo "install.sh: this is for Debian"; exit 1; }
cd "$(dirname "$0")/../.."
[ -f server/Makefile ] || { echo "install.sh: run it from the game's code"; exit 1; }

DEPLOY=server/deploy
BIN=/opt/bs2server
DATA=/var/lib/bs2server
WORLD=$DATA/world

echo "== compiler"
apt-get update -q
apt-get install -y -q gcc make

echo "== build"
make -C server

echo "== users"
id bs2 > /dev/null 2>&1 || useradd --system --home-dir "$DATA" --shell /usr/sbin/nologin bs2
id bs2console > /dev/null 2>&1 || useradd --create-home --shell /bin/sh bs2console

echo "== files"
install -d -m 755 "$BIN"
install -m 755 server/build/bs2server server/build/bsbot "$BIN/"
install -d -o bs2 -g bs2 -m 755 "$DATA" "$WORLD"
if [ ! -f "$WORLD/server.cfg" ]; then
    SEED=$(od -An -N4 -tu4 /dev/urandom | tr -d ' ')
    cat > "$WORLD/server.cfg" <<EOF
# Blocksmith 2 server settings (docs/multiplayer.md); restart to apply:
#   systemctl restart bs2server
port = 25570
seed = $SEED
mode = survival
death = normal
max_players = 8
view = 6
motd = WELCOME
# proxy_protocol: on only behind a playit.gg tunnel with proxy protocol v2 (docs/multiplayer.md)
proxy_protocol = off
EOF
    chown bs2:bs2 "$WORLD/server.cfg"
    chmod 644 "$WORLD/server.cfg"
fi
install -o bs2console -g bs2console -m 644 "$DEPLOY/bs2console.profile" /home/bs2console/.profile

echo "== services"
install -m 644 "$DEPLOY/bs2server.service" /etc/systemd/system/bs2server.service
install -d -m 755 /etc/systemd/system/getty@tty1.service.d
install -m 644 "$DEPLOY/getty-tty1-override.conf" /etc/systemd/system/getty@tty1.service.d/override.conf
systemctl daemon-reload
systemctl enable bs2server
systemctl restart bs2server
systemctl restart getty@tty1

PORT=$(sed -n 's/^port *= *\([0-9]*\).*/\1/p' "$WORLD/server.cfg")
PORT=${PORT:-25570}
echo
echo "Done. The server is on TCP port $PORT; tty1 shows its console."
echo "Players at home join with this box's address:"
hostname -I 2>/dev/null || true
echo "Players elsewhere: forward TCP $PORT on the router to this box. On the"
echo "tty1 console, type I, a space and the router's public address, then"
echo "Enter: that is the invite code to send them (docs/multiplayer.md)."
