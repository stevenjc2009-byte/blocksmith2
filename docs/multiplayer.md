# Multiplayer

Blocksmith 2 multiplayer is one dedicated server (`bs2server`) that many
3DS players join over TCP. The server owns the world. Each client builds
the land itself from the seed and only hears about what is different.

| Part | Where |
|---|---|
| Message format, frames, lists | `include/net_msg.h`, `net_list.h`, `net_frame.h`, `net_buf.h` |
| Client core (3DS and PC bots) | `include/netclient.h`, `source/netclient*.c` |
| Invite codes, player names | `include/invite.h`, `include/netname.h` |
| Server world and rules (no sockets) | `server/srv.h`, `server/srv_*.c` |
| Server program, sockets, console | `server/server_main.c`, `server/sock.c`, `server/server_admin.c` |
| PC test players | `server/bsbot.c`, `server/bsbot_play.c`, `tools/mp-bots.sh` |
| Debian install | `server/deploy/` |

## Running a server

### On a Debian 12 or 13 box (for example a Proxmox VM)

Copy the game's code to the box, then run this as root:

    sh server/deploy/install.sh

The script does the following:

- Builds the server and makes two users. `bs2` runs the service. `bs2console` is logged in on tty1 automatically.
- Puts the world in `/var/lib/bs2server/world` and writes `server.cfg` there with a random seed.
- Starts `bs2server.service`. tty1, the Proxmox console, shows the live console screen.

If you run it again, it updates the program and keeps the world, the settings and the bans.

`server.cfg` keys:

| Key | Values |
|---|---|
| `port` | default 25570 |
| `seed` | any number. If it is missing, the server picks a random one (or the saved world's) and writes it into `server.cfg`, so a restart keeps the same land. |
| `mode` | `survival` or `creative` |
| `death` | `normal`, `keep` or `one` |
| `max_players` | 1 to 32 |
| `view` | chunks each way that edits are sent, 2 to 16 |
| `motd` | up to 32 characters |
| `proxy_protocol` | `on` or `off` (default `off`): read a PROXY header from a local tunnel, see "No port forwarding: playit.gg" |
| `pvp` | `on` or `off` (default `off`): players can hurt each other with R (survival only). A kill is told to everyone in chat: `BOB WAS KILLED BY ALICE`. |
| `sleep` | 1 to 100 (default `50`): the percent of players who must be in bed to sleep the night. Players count if they are alive, above and not crossing a rift. L on a bed at night puts you in it; getting up (walking a block away) or dying takes you out. Everyone is told `ALICE IS IN BED (1 OF 2)`; once enough are in bed it is the next morning for all: `THE NIGHT WAS SLEPT AWAY`. The game shows the server's moon too. |

Restart the server to apply changes: `systemctl restart bs2server`.

### By hand, on any PC

    make -C server              # or, on this Windows PC: sh tools/dkp-make.sh server
    server/build/bs2server --dir world --port 25570

Stop it with Ctrl+C. It saves first. It also autosaves every 2 minutes. Every
file is written to a temporary file and then renamed, so a crash never leaves
half a file.

## The console

`bs2server --dash` shows the console screen. On the box, tty1 shows it already.
The screen has three parts:

- The header: port, uptime, players, seed, mode, day and weather.
- Tick time, bytes a second in and out, and edits (refused and kept).
- A players table and the last 8 log lines.

The players table has these columns: slot, name, ping, position, time online, address.

Type a key, then Enter:

| Key | Does |
|---|---|
| `K 3` or `K STEVE` | Kick slot 3, or the player named STEVE. They can join again. |
| `B 3` | Ban: kick them, then turn away their id and their address. Kept in `bans.txt`. |
| `U` | List bans. |
| `U 0` | Lift ban 0. |
| `I` | Invite codes for this machine's addresses, and how to set up port forwarding. |
| `I 81.2.3.4` | The invite code for that address. Use the router's public address. |
| `I name.gl.at.ply.gg:12345` | A tunnel's address (host:port): printed as the address to share. Invite codes hold only an IPv4 address, so no code is made for a name. |
| `S` | Save now. |
| `Q` | Save and stop the server. |
| `P` | Players: slot, name, ping and position, one line each. |
| `O STEVE` | Make the player on now named STEVE an admin, or, if they are one, no longer. `O` alone lists the admins. Kept in `ops.txt` (by the 3DS's id, not the name: a new name keeps it). |

### Commands in chat

A player types a chat line starting with `/` (sent as `!`) or `!`. The answer goes to them only; nobody else sees the line.

| Command | Who | Does |
|---|---|---|
| `!HELP` | anyone | The commands they may use. |
| `!WHO` | anyone | Who is on. |
| `!TIME` | anyone | The day and the time of day. |
| `!SPAWN` | anyone | Back to the world's spawn (not from the underworld). |
| `!SETHOME`, `!HOME` | anyone | Keep where they stand as their home; go back there (same world only). Kept in `homes.txt`. |
| `!CLAIM` | anyone | Claim the chunk they stand in (16 by 16 blocks, all its height, in that world). 4 claims each; admins have no limit. |
| `!UNCLAIM` | owner or admin | Give back the claimed chunk they stand in. |
| `!LAND` | anyone | Whose the chunk they stand in is, and whether they may build there. |
| `!TRUST NAME`, `!UNTRUST NAME` | anyone | Let a player who is on build on all their claims; stop that (by name, on or not). |
| `!DAY`, `!NIGHT` | admin | The morning or the night, forward (never back). Everyone is told who did it. |
| `!RAIN`, `!CLEAR` | admin | Rain or clear weather, for at least 10 minutes. |
| `!PVP ON`, `!PVP OFF` | admin | Fighting between players on or off until the server restarts (`server.cfg` sets it at start). |
| `!KICK NAME` | admin | Kick a player (not themselves). |
| `!TP NAME` | admin | Go to a player in the same world. |

`!SPAWN`, `!HOME` and `!TP` refuse while the player is dead, riding, or crossing between worlds. Admins are made only from the console (`O`), never in chat, and there are no passwords.

On a claimed chunk only its owner, players they trust and admins may break or place blocks, open chests and furnaces, or write on signs. Anyone else's edit is put back and they are told `THIS LAND IS ALICE'S` (at most every 3 seconds). Claims and trust go by the 3DS's id, so a renamed player keeps them. Explosions, fire and flowing water still reach claimed land. Claims are kept in `claims.txt`.

### Waypoints

On the touch map, MARK turns on waypoint mode; a tap on a column then asks for a name (blank gives `MARK 1` and so on) and, on a server, who sees it: **Only me** or **Everyone**. A tap on one of your own (within 3 blocks) renames it, changes who sees it, or removes it. Each player has 8; up to 24 other players' shared waypoints are drawn as open squares in their colour, yours as filled squares, in the world you are in. In single player only the name is asked and they are kept in the world's `waypoints.dat`. On a server, yours are kept by the server (by the 3DS's id) and sent back when you join, with the others' shared ones; at most 256 are kept in all.

The same lines work from a shell on the box: `bs2server --admin "k 3"`.
The admin socket listens only on 127.0.0.1, on port+1.

## Inviting players

- **Same home network:** players type the box's LAN address, for example `192.168.0.50`. They can also type the LAN invite code that `I` shows.
- **Over the internet:**
  1. On the router, forward TCP port 25570 to the box. The install does not touch the router or any firewall.
  2. Find the router's public address on its status page.
  3. Type `I` and that address on the console.
  4. Send the code to your friends.

Codes look like `ABCD-EFGH` for the usual port, or `ABCD-EFGH-JKMN` for any other port.

Codes use Crockford base 32, so letters that look alike are read as the same.
Every code ends in a CRC, so a mistyped letter is turned away rather than
sent to a wrong address. The join screen also accepts a plain address, `a.b.c.d` or `a.b.c.d:port`,
and a host name with its port, `name.example.com:12345` (letters, digits, dots and dashes; the
port is required). The name is looked up when you press A; the screen says JOINING until it
answers, and says SERVER NAME NOT FOUND if the name does not exist. The last address typed is
kept in `join.dat`.

## No port forwarding: playit.gg

A tunnel service gives the server a public address without touching the router. The agent runs
on the server box and connects out to playit.gg, and to the game on `127.0.0.1:25570`.

1. Install the agent from playit's official apt repository (follow the current instructions on
   playit.gg, "Linux, Debian/Ubuntu"), then start it: `systemctl enable --now playit`.
2. Read its log (`journalctl -u playit`) for the claim link. Open it in a browser and sign in
   to link the agent to your playit account.
3. In the playit dashboard, make a **TCP** tunnel to local address `127.0.0.1`, port `25570`.
   Turn on **proxy protocol v2** on that tunnel.
4. In `server.cfg` set `proxy_protocol = on` and restart: `systemctl restart bs2server`.
5. Share the address the dashboard shows, for example `name.gl.at.ply.gg:12345`. Players type
   it on the JOIN SERVER screen as `host.name:port`. Type `I name.gl.at.ply.gg:12345` on the
   console to see it printed as the address to share (no code: invite codes hold only IPv4).

Both switches must be on together. With the tunnel's header on but `proxy_protocol` off, no
one can join (the header is not a hello). With `proxy_protocol` on but no header, the same.

What the server does: it reads the header only on a connection that comes from `127.x.x.x`
(the tunnel), never on one from a real address, so a player on the network cannot claim another
address. The header's address becomes the player's address in the players table, the per-address
limit (8 connections) and bans. A connection that is still `127.x` is the tunnel itself, so it is
never banned or counted by address; a ban of such a player holds by lasting id only. A bad or
slow header closes the connection (10 seconds at most, the same wait as for a hello). Version 2
(binary, IPv4 and IPv6) and version 1 (text, IPv4) are both read; an IPv6 player is shown as a
made-up address in `240.0.0.0/4` that stays the same for that player.

## Protocol (version 1)

### Frames and numbers

- Every frame is a little-endian `u16` length (1 to 4096), then that many bytes.
- The first byte of a frame is its type.
- Positions are `i32` fixed point, with 32 units to a block.
- Yaw is a `u8`, 256 to a turn.
- Both sides check every field. A broken frame closes the connection.

### Server rate and range

- The server steps the world 20 times a second.
- It sends the players, creatures and drops lists 10 times a second. Each list has only what changed for that player since its last one.
- It sends other players within 96 blocks.
- It sends creatures and drops within 48 blocks.
- A creature goes to a player only when it moved, turned or changed state since that player's last list. Creatures more than 32 blocks from the player go 5 times a second, nearer ones 10 times.
- It sends block edits for the chunks within `view` of the player.

### Client to server

| Type | Name | Carries |
|---|---|---|
| 1 | HELLO | magic `BS2M`, version, 8-byte lasting id, name, outfit (7 bytes) |
| 2 | STATE | seq, feet position, yaw, pitch, flags (walk, sneak, ride, sleep, ground, water, dead, respawn), swing count, held id, health. Sent 10 a second, and only when it changed. |
| 3 | EDIT | up to 32 cells (x, y, z, block, state). Checked for reach (8 blocks from the eye), rate (40 a second, burst 120) and game mode. A refused cell is sent back as it really is. |
| 4 | CHAT | text, up to 80 characters |
| 5 | PONG | the ping's token |
| 6, 7, 8 | BOX_OPEN, BOX_SLOT, BOX_CLOSE | open a chest or furnace, set one of its slots, close it |
| 9 | HIT | creature number |
| 10 | INV | the 36 bag and hotbar slots. At most once a second, when they changed. Kept by id. |
| 11 | DROP | item, count, position |
| 12 | SIGN | position, text |
| 13 | BYE | leaving |
| 17 | PVP | the slot of the player hit (version 8). Nothing happens unless `pvp = on`, the server is in survival, both are alive in the same world, the target is within reach (9 blocks from the eye to its middle) and the hitter's last hit was 0.4 s ago or more. A hit sends the target a HURT: the hand's damage, knocked away from the hitter. |

### Server to client

| Type | Name | Carries |
|---|---|---|
| 64 | WELCOME | slot, unique name, seed, mode, death rule, view, time, weather, position, CRC of the seed's land, saved bag, motd |
| 65 | REJECT | code (version, banned, full, bad) and reason |
| 66 | ROSTER | a player came or went: slot, name, outfit |
| 67 | PLAYERS | per player in range: a mask, then only the changed fields. Fields: step `i16`×3, or a whole position; look; flags; swings; held; health; gone. |
| 68 | EDITS | one chunk's cells. The first frame on entering a chunk carries CLEAR. |
| 69 | FORGET | a chunk went out of range |
| 70 | CHAT | from a slot or the server, and the text |
| 71 | PING | token, and the last round trip in ms |
| 72 | KICK | reason. Then the socket closes. |
| 73, 77 | CREATURES, DROPS | the same delta lists as PLAYERS: new (kind, count, position), step, yaw, flags, gone |
| 74 | TIME | time of day and weather, every 10 s |
| 75, 76 | BOX, BOX_SLOT | the open box's 27 slots and furnace progress, or one changed slot |
| 78 | GIVE | an item picked up |
| 79 | HURT | damage and knockback |
| 80 | TELEPORT | the server moved you, for example after a respawn or a refused move |
| 81 | SIGN | a sign's text |

### Names

A name is 1 to 16 characters. The server cleans it: capital letters, digits
and a few marks. An empty name gets a default. A name already in use gets a
number on the end, so `ALICE` becomes `ALICE2`.

### Saved on the server

| Saved | File |
|---|---|
| Block edits, by region | `regions/` |
| Seed, time, weather, chests, signs, creatures, and each player's position and bag by id | `world.dat` |
| Bans | `bans.txt` |
| Claimed chunks and who is trusted on them | `claims.txt` |
| Each player's waypoints (UI-1) | `marks.txt` |

## Client API (for the 3DS side)

`netclient.h` has no sockets and no clock of its own. The 3DS side does this:

1. Connect a non-blocking TCP socket (`invite_parse()` turns what the player typed into an address).
2. Call `netclient_init(&nc, id, name, outfit)`, then `netclient_start(&nc)`.
3. Every frame:
   - Pass the bytes the socket read to `netclient_feed()`. If it returns false, close the socket.
   - Call `netclient_tick(&nc, dt)`.
   - Write the bytes from `netclient_out()` to the socket.
   - Call `netclient_sent(&nc, k)` with how many bytes were written.
4. Tell the server what the player does:
   - `netclient_set_state()` each frame, with position, look, flags, swing count, held item and health.
   - `netclient_edit()`, `netclient_chat()`.
   - `netclient_box_open()`, `netclient_box_slot()`, `netclient_box_close()`.
   - `netclient_hit()`, `netclient_set_inv()`, `netclient_drop()`, `netclient_sign()`, `netclient_bye()`.
5. Read what happened with `netclient_event()`:

   | Event | What to do |
   |---|---|
   | WELCOME | Check `welcome.gen_crc` against `net_gen_crc(seed)`. If they differ, the game versions differ. |
   | REJECTED, KICKED | Show the reason. |
   | ROSTER | A player came or went. |
   | EDIT | Set the cell if its chunk is loaded. |
   | CHUNK | Re-apply that chunk's edits. |
   | FORGET | The chunk's edits are dropped. |
   | CHAT, BOX, BOX_SLOT, GIVE, HURT, TELEPORT, SIGN, TIME | Handle each in the game. |

6. When a chunk loads from the seed, call `netclient_apply(&nc, chunk, cx, cz)` to put the server's edits on it.
7. Draw the other players with `netclient_remote_pose(&nc, slot, &pose)`.
   - The pose is smoothed over the real gap between the server's updates, kept to 0.1 to 0.25 s.
   - It carries the walk, sneak, swing and held item that `figure.h` needs.
   - The name tag is `nc.remote[slot].name`.
8. Draw creatures and drops with `netclient_thing_pose()`.

### In the game (row 9-15)

| What | Where |
|---|---|
| JOIN SERVER screen (D-pad Left or JOIN on the start screens): Y name tag, X server code, A join | `source/joinscreen.c`, `source/joinform*.c` |
| Name tag, code and lasting id, kept between runs | `sdmc:/3ds/blocksmith2/join.dat` (`joinform.h`) |
| Socket (soc:u, never blocking) | `source/netsock_3ds.c` |
| The pump, edits both ways, ending | `source/netplay.c` |
| The game on a server: bag, hurt, chests, position sent | `source/game_net.c` |
| Server animals and drops copied into the game's | `source/game_net_mirror.c` |
| Other players into the bodies and name tags (row 9-16) | `source/game_net_remotes.c` |
| The game's loop, on a server or not | `source/game.c`, `source/game_loop.c` |

On a server nothing is saved on the SD card except the settings. The server
grows the crops and runs the water. START leaves the server. A kick, a ban
or the server going away shows why, then goes back to the start screens.
Other players: each frame after the pump, `game_net_frame()` calls
`game_net_remotes_sync()` (`source/game_net_remotes.c`), which copies
`netclient`'s list into `remote_players()` (`include/remoteplayer.h`).
A player seen joins with the name they chose on the join form; a new
place goes to `remote_update()`, a hit or place (R or L) swings, held and
sneak are copied, one gone leaves. `view_draw()` draws the bodies and
name tags (`remote_draw()`, `remote_draw_tags()`). Your own slot is left out.

## Testing

| What | Where | Runs |
|---|---|---|
| Unit tests | `tests/test_net_*.c`, `test_invite.c`, `test_netclient.c`, `test_server*.c` | in the PC suite (`make test`) |

The `test_server*.c` tests run the real server code and three clients in one
process, with a memcpy standing in for the wire.

Over real sockets:

    make -C server && sh tools/mp-bots.sh [work dir] [port]

`tools/mp-bots.sh` checks these, in about a minute:

- Three bots see each other move, dig, fill a chest and chat.
- A fourth bot 150 blocks away hears none of it.
- A kick closes the socket.
- A chest survives a restart.
- A ban survives a restart, and an unban lets the player back in.

It prints bytes a second for each bot, idle and walking.
