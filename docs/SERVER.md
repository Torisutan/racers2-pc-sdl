# The server for games over the internet

`racers2-server` introduces players to each other and passes packets on for those who cannot reach each other ([INTERNET.md](INTERNET.md), packets in [NETWORK.md](NETWORK.md)). It needs no
files of the game, keeps nothing on the disk and writes down no addresses, only how many games there are. Anybody can run one. This is how to do it at home on a Linux computer with systemd that
is always on, such as a Raspberry Pi, behind a connection with IPv6.

`server.example.org` stands for the name of your own.

## 1. The program

```
cmake -S . -B build/server -DCMAKE_BUILD_TYPE=Release
cmake --build build/server --target racers2-server
sudo bash tools/server/install.sh build/server/racers2-server
```

CMake asks for SDL 3, as for the game, but the server does not use it.

It starts with the computer and again after a fault, without rights: it has no user of its own that lasts, sees no home folders and may write no files. The second number in
`racers2-server.service` is how many kilobytes per second it may relay for all together, so that it does not use up the upload. A guest needs 11 to 18.

- `systemctl status racers2-server`: does it run? `journalctl -u racers2-server`: how many games there were
- `sudo bash tools/server/install.sh --remove` takes it away again

## 2. The name

A connection at home gets other addresses from time to time. `racers2-dns.sh` looks every 5 minutes and tells a DynDNS service about a new one. It has to run on the server itself:
with IPv6 each computer has its own address, and a router would send that of the router.

Example INWX: set up a DynDNS access for `server.example.org` there, with a user name and a password of its own. Then on the server, as root, the file `/etc/racers2-dns.conf`:

```
USER='name of the DynDNS access'
PASSWORD='its password'
URL='https://dyndns.inwx.com/nic/update?myipv6='
```

`sudo chmod 600 /etc/racers2-dns.conf`, then `sudo systemctl start racers2-dns` and `journalctl -u racers2-dns`.

The name must have an AAAA record only. If `*.example.org` has an IPv4 address, `server.example.org` gets it too as long as it has no record of its own.

## 3. The router

Open UDP port 2310 with IPv6 for this one computer, nothing else. The address for that is what `racers2-dns.sh --show` says; routers often want only its second half (the interface ID), which stays the
same when the connection gets new addresses.

## 4. Does it work?

Try it with one player on another connection with IPv6, for example through the access point of a phone. In the own network a game reaches the server even if the router is closed to the outside.

Both write the server into `settings.ini` (or start with `/server server.example.org`):

```
[Network]
Server = server.example.org
```

Then "2 Player", "Internet": one opens a game, and the other one finds it in the list.

A game that is not in the list for everybody only works from the command line so far:

- The one who opens the game: `racers2 /codefile code.txt`, then a network game in the menu. The code is in `code.txt`
- The one who joins: `racers2 /code CODE`, then the list of network games
