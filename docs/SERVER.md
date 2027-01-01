# The server for games over the internet

`racers2-server` runs the races behind "Internet" in the menu of the LEGO Racers 2 port and keeps the list of open games. If all its rooms are taken, or with a code for friends, a player is the host: then it
introduces the players to each other, and passes packets on for those who cannot reach each other. Anybody can run one, at home or on a rented computer. It needs no files of the game, keeps nothing on the disk and writes down no addresses, only how many games there are.
How it works is in [INTERNET.md](https://github.com/Torisutan/racers2-pc-sdl/blob/main/docs/INTERNET.md), the packets are in [NETWORK.md](https://github.com/Torisutan/racers2-pc-sdl/blob/main/docs/NETWORK.md).

Only one person needs the server. The others enter its name in the game: [For the players](#5-for-the-players).

`server.example.org` stands for the name of your own.

## What it needs

- A computer that is on while people play: Linux on x64 or arm64 with glibc 2.35 or newer (Ubuntu 22.04, Debian 12, Raspberry Pi OS 12 with 64 bits), or Windows 10 or 11 on x64. A Raspberry Pi is
  enough: the service gets at most 128 MB of memory. Others build it themselves ([below](#building-it))
- For Docker: Docker with Compose on such a Linux computer
- UDP port 2310, open from the internet to that computer. No other port, no TCP
- An address that the players can reach, and a name for it if it changes

Which players can reach it depends on its addresses:

| The server has | It can be reached by |
|---|---|
| IPv6 only, such as at home behind DS-Lite or carrier-grade NAT | players with IPv6 |
| a public IPv4 address only | players with IPv4 |
| both, such as most rented servers | everybody |

A host with IPv6 only and a guest with IPv4 only never reach each other directly. They can only play through a server that has both.

## 1. The program

### Linux with systemd

Download the `.tar.gz` for the computer (`uname -m` says `x86_64` for x64 and `aarch64` for arm64), then:

```
tar xf racers2-server-*-Linux-*.tar.gz
cd racers2-server-*/
sudo bash install.sh
```

At the end it shows `active (running)` and `Listening on port 2310, 16 rooms`. The server now starts with the computer and again after a fault. It runs without rights: it has no user of its own that lasts, sees no home
folders and may write no files.

- `systemctl status racers2-server`: does it run? `journalctl -u racers2-server`: how many games there were
- A newer version: the same three lines again
- `sudo bash install.sh --remove` takes it away again, but leaves `/etc/racers2-dns.conf`

To only try it, or on a Linux without systemd: `./racers2-server`. Ctrl+C ends it.

### Docker Compose

Instead of `install.sh`, for example on a NAS. The Linux package has a `compose.yaml` and a `Dockerfile`; in its folder:

```
docker compose up -d --build
docker compose logs
```

The logs say `Listening on port 2310, 16 rooms`. The server now starts with Docker and again after a fault. It runs as `nobody`, without rights and with a file system it cannot write to.

- A newer version: unpack it and enter the first line again in its folder
- `docker compose down` takes it away again
- Port, relay and rooms ([below](#port-and-relay)) are the numbers at `command` in `compose.yaml`

The container uses the network of the computer itself (`network_mode: host`), and has to: with a network of Docker's own the server would see Docker's address instead of the players' and could not
introduce them to each other. So there is no `ports:`, and it is meant for Docker on Linux, not for Docker Desktop on Windows or a Mac.

If the address of the computer changes, `racers2-dns.sh` ([The name](#2-the-name)) runs on the computer, not in the container. Without systemd, as root: `mkdir -p /var/lib/racers2-dns`, and every 5 minutes with
cron `*/5 * * * * /path/to/racers2-dns.sh`.

### Windows

Unpack the `.zip`, for example to `C:\racers2-server`, and start `racers2-server.exe`. It says `Listening on port 2310, 16 rooms` and runs until its window is closed. Windows may warn about an unknown program,
because it has no signature.

To let it start with the computer, without a window, and to open the port in the firewall of Windows, enter this in a PowerShell that was started as administrator:

```
New-NetFirewallRule -DisplayName racers2-server -Direction Inbound -Protocol UDP -LocalPort 2310 -Action Allow
$settings = New-ScheduledTaskSettingsSet -ExecutionTimeLimit 0 -RestartCount 999 -RestartInterval (New-TimeSpan -Minutes 1) -AllowStartIfOnBatteries -DontStopIfGoingOnBatteries
Register-ScheduledTask racers2-server -Action (New-ScheduledTaskAction C:\racers2-server\racers2-server.exe) -Trigger (New-ScheduledTaskTrigger -AtStartup) -User "NT AUTHORITY\LOCAL SERVICE" -Settings $settings
Start-ScheduledTask racers2-server
```

`Unregister-ScheduledTask racers2-server` and `Remove-NetFirewallRule -DisplayName racers2-server` take both away again.

### Port and relay

`racers2-server [port [relay [rooms]]]`: `rooms` is how many races can run on the server at once, 16 without a number and 256 at most; 0 leaves that to the players. A player needs 3 to 6 kilobytes per second.
 `relay` is how many kilobytes per second it may pass on for all players together who cannot reach each other, so that it does not use up the upload. A guest needs 11 to 18.
Without numbers it is port 2310 and 1000 kilobytes; `racers2-server 2310 0` passes nothing on. With another port the players write it behind the name: `server.example.org:2400`.

For the service on Linux: `sudo systemctl edit racers2-server`, enter this, save, then `sudo systemctl restart racers2-server`. A newer version leaves it as it is.

```
[Service]
ExecStart=
ExecStart=/usr/local/bin/racers2-server 2310 500
```

There is room for 1024 games and 256 relayed guests, 16 of each from one address.

## 2. The name

A rented server has a fixed address: enter it at the provider of your domain as an A record (IPv4) and an AAAA record (IPv6). The players can also use the address itself, IPv6 with a port in brackets:
`[2001:db8::1]:2310`.

A connection at home gets other addresses from time to time, so a DynDNS service has to know the new one. With IPv4 the router can usually tell it. With IPv6 each computer has its own address, and
a router would send that of the router. For that, `racers2-dns.sh` on the server itself looks every 5 minutes. It only does something if there is a file `/etc/racers2-dns.conf`.

Example INWX: set up a DynDNS access for `server.example.org` there, with a user name and a password of its own. Then on the server, as root, the file `/etc/racers2-dns.conf`:

```
USER='name of the DynDNS access'
PASSWORD='its password'
URL='https://dyndns.inwx.com/nic/update?myipv6='
```

`sudo chmod 600 /etc/racers2-dns.conf`, then `sudo systemctl start racers2-dns` and `journalctl -u racers2-dns`. Other services work if they take user and password that way, the address at the end of the
URL, and answer `good` or `nochg`.

If the server can only be reached with IPv6, the name must have an AAAA record only. If `*.example.org` has an IPv4 address, `server.example.org` gets it too as long as it has no record of its own.

## 3. The router and the firewall

- IPv6: open UDP port 2310 for this one computer, nothing else. Its address is what `racers2-dns.sh --show` says; routers often want only its second half (the interface ID), which stays the same when the
  connection gets new addresses
- IPv4: forward UDP port 2310 to this computer. That needs a public IPv4 address: if the router shows another one than a website that tells you yours, there is none
- A firewall on the server itself: `sudo ufw allow 2310/udp`, or `sudo firewall-cmd --permanent --add-port=2310/udp && sudo firewall-cmd --reload`. Rented servers often have one more on the provider's website

## 4. Does it work?

Try it with one player on another connection, for example through the access point of a phone. In the own network a game reaches the server even if the router is closed to the outside. One opens a game under
"Internet", and the other one finds it in the list. The server then writes `rooms: 1 with 2 players` at the end of a line.

| | |
|---|---|
| `Port 2310 is taken` | it runs already, perhaps as a service |
| The game says that the server does not answer | the name, the router, the firewall; or the player has only IPv4 and the server only IPv6 |
| It works at home, but not from outside | the router or the firewall |
| It worked until yesterday | the address has changed: `journalctl -u racers2-dns`, and does the name have the new one (`nslookup server.example.org`)? |

## 5. For the players

Everybody enters the server in `settings.ini`. The game creates this file at its first start in `Documents\Games\LEGO Racers 2`, on Linux in the same folder below the documents:

```
[Network]
Server = server.example.org
```

Then "Multiplayer", "Internet": one opens a game, and the others find it in the list. The game need not be started again after a change. `/server server.example.org` on the command line does the same.
All players need the same version of the game. Up to 0.1.0-beta.9 a player is always the host.

A game that is not in the list for everybody only works from the command line so far:

- The one who opens the game: `racers2 /codefile code.txt`, then a network game in the menu. The code is in `code.txt`
- The one who joins: `racers2 /code CODE`, then the list of network games

## What others see

If the server is stopped or started again, the races on it go on alone at each player, and lobbies close.

In a room the server is one end of each connection: it sees the inputs, the cars and the names of the players and what they write in the lobby. It keeps none of that after the race and writes none of it down. The players
of a room do not learn each other's addresses.

The rest is for games in which a player is the host. Players who race with each other learn each other's addresses, as in most games without a central server. The list of games contains none. The server sees the addresses of those who ask it, but writes none down.
It cannot read the packets that it passes on.

## Building it

It needs only CMake 3.24 and a C++17 compiler:

```
cmake -S . -B build/server -DLR2_ONLY_SERVER=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build/server --config Release
sudo bash tools/server/install.sh build/server/racers2-server
```
