The server that brings players of the LEGO Racers 2 port together over the internet, for those who want to run one. **To play you do not need this**, only the
[game](https://github.com/Torisutan/racers2-pc-sdl/releases) and the name of somebody's server.

Since this version it **runs the races itself**. It also introduces players to each other, keeps the list of open games behind "Internet" in the menu, and passes packets on for those who cannot reach each other. It needs no files of the game, keeps nothing on the
disk and writes down no addresses.

| System | File |
|---|---|
| Linux, PC | `Linux-x64.tar.gz` |
| Linux, ARM with 64 bit, such as a Raspberry Pi 4 | `Linux-arm64.tar.gz` |
| Windows 10 and 11, 64 bit | `Windows-x64.zip` |

The Linux programs need glibc 2.35 or newer: Ubuntu 22.04, Debian 12, Raspberry Pi OS 12.

## New since beta.1

- **The races run on the server.** No player is the host any more: if the one who opened the game leaves, the race goes on for the others. Whoever loses the connection for up to 20 seconds
  comes back into the race; meanwhile the computer drives the car. 16 races can run at once, the third number on the command line changes that
- It needs little: on a Raspberry Pi 4 about a seventh of one processor core and 6 MB of memory with about ten players
- When it is stopped, the players hear of it at once and go on alone
- This needs version 0.1.0-beta.10 of the game. Games with beta.9 and older still find each other through this server, and there a player is the host. Games with beta.10 also work with the
  server beta.1, but without the races on the server. Players with beta.10 and with older versions cannot play together

To update, do the same as for the first time, with the new files. An entry of your own for the numbers stays as it is.

## In short

**Linux with systemd**: installs it as a service without rights, which starts with the computer

```
tar xf racers2-server-*-Linux-*.tar.gz
cd racers2-server-*/
sudo bash install.sh
```

**Docker Compose** on Linux, instead of the last line

```
docker compose up -d --build
```

**Windows**: unpack it and start `racers2-server.exe`

Then open **UDP port 2310** in the router and the firewall for this computer. Every player enters its name or address in `settings.ini` of the game, and chooses "Multiplayer", "Internet" ("2 Player" up to version 0.1.0-beta.10):

```
[Network]
Server = server.example.org
```

This needs version 0.1.0-beta.6 of the game or newer, and beta.10 for races on the server.

## Everything else

`README.md` in each package has all of it, also [here](https://github.com/Torisutan/racers2-pc-sdl/blob/main/docs/SERVER.md): IPv4 and IPv6 and who can reach which server, a name for a connection whose
address changes (DynDNS), router and firewall, how to test it, another port, a limit for the upload, start with Windows, newer versions, how to remove it, and what to do if it does not work.

## Not tested much

It has been tested with races between computers in a local network and in simulated ones with routers, firewalls and NAT, not yet from outside over a real internet connection, nor with many players at once.
The start with Windows has been tested least. Please tell in an [issue](https://github.com/Torisutan/racers2-pc-sdl/issues) how it goes.
