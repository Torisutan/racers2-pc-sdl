The server that brings players of the LEGO Racers 2 port together over the internet, for those who want to run one. **To play you do not need this**, only the
[game](https://github.com/Torisutan/racers2-pc-sdl/releases) and the name of somebody's server.

It introduces players to each other, keeps the list of open games behind "Internet" in the menu, and passes packets on for those who cannot reach each other. It needs no files of the game, keeps nothing on the
disk and writes down no addresses.

| System | File |
|---|---|
| Linux, PC | `Linux-x64.tar.gz` |
| Linux, ARM with 64 bit, such as a Raspberry Pi 4 | `Linux-arm64.tar.gz` |
| Windows 10 and 11, 64 bit | `Windows-x64.zip` |

The Linux programs need glibc 2.35 or newer: Ubuntu 22.04, Debian 12, Raspberry Pi OS 12.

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

Then open **UDP port 2310** in the router and the firewall for this computer. Every player enters its name or address in `settings.ini` of the game, and chooses "2 Player", "Internet":

```
[Network]
Server = server.example.org
```

This needs version 0.1.0-beta.6 of the game or newer.

## Everything else

`README.md` in each package has all of it, also [here](https://github.com/Torisutan/racers2-pc-sdl/blob/main/docs/SERVER.md): IPv4 and IPv6 and who can reach which server, a name for a connection whose
address changes (DynDNS), router and firewall, how to test it, another port, a limit for the upload, start with Windows, newer versions, how to remove it, and what to do if it does not work.

## Not tested much

It has been tested with races between computers in a local network and in simulated ones with routers, firewalls and NAT, not yet from outside over a real internet connection, nor with many players at once.
The start with Windows has been tested least. Please tell in an [issue](https://github.com/Torisutan/racers2-pc-sdl/issues) how it goes.
