# Games over the internet

The plan of 2026-12-26, and since 2026-12-28 a list of public games, see below. The server introduces the players and relays (`tools/server`, packets in docs/NETWORK.md). Public games are in the
menu under "Internet"; a game only for friends, with a code, is started from the command line: the host with `/server NAME /codefile FILE`, which writes the code of the game into the file, the guest with `/server NAME /code CODE`. The local network and `/address` work already, see docs/NETWORK.md.

The goal: a player opens a game, friends join it, and nobody sets up a router. On every system, encrypted, without running costs if possible.

## What is in the way

| Player's connection | What reaches the player from outside |
|---|---|
| IPv6 | nothing that was not asked for: the router has a firewall, but addresses stay as they are |
| own IPv4 address | nothing that was not asked for, and the router also replaces the address and the port (NAT) |
| shared IPv4 address (DS-Lite, carrier-grade NAT) | the same twice, and the player cannot set up the outer router at all |

What was asked for does get in: a router lets a packet through if one has just gone out to the same address. So if both sides send to each other
at the same time, both routers take it as an answer ("hole punching"). They only need to know each other's address, and somebody has to tell them.

- IPv6: RFC 6092 (REC-14, REC-17) wants routers at home to behave like this, and to remember it for at least 2 minutes. We send every 500 ms.
- IPv4: RFC 4787 wants a router to use the same outer port for all destinations, and RFC 6888 (REQ-1) and RFC 6333 (8.2) demand that from shared
  addresses as well. Routers that do not keep to it exist, mostly in companies. With those only a relay helps.

These are the standards, not what each router does. That has to be tried with real connections. So far tried with two Linux computers as routers (network namespaces, nftables):
through two firewalls with IPv6 and through two routers with NAT and IPv4 the guest is in the race after less than 2 seconds. If one of the two routers uses another port for each destination
and the other one lets in only what comes from the port it knows, they do not find each other, as expected. Then the relay takes over, and the guest is in the race
after less than 6 seconds, also in a race of eight with seven relayed guests.

How to run the server: [SERVER.md](SERVER.md).

## The ways compared

| Way | Who gets in | Running costs | Work |
|---|---|---|---|
| The host opens a port in the router (works now, `/address`) | everybody who has the same kind of address as the host; not to a host with a shared IPv4 address | none | none |
| The game asks the router to open the port (UPnP, PCP) | the same, if the router allows it. Many have it switched off | none | a library and its upkeep for each system, for something that hole punching mostly makes unnecessary |
| **A server that introduces the players** | everybody with IPv6 among each other; with IPv4 all but those behind the routers named above | none on a Raspberry Pi | a small program and a few packets in the game |
| A relay beside it, which passes on all packets | with IPv6 everybody | none on a Raspberry Pi, but it uses the upload at home: 18 kilobytes per second for each relayed guest in a race of eight | little, once there is the server |
| A rented server with IPv4 and IPv6 for both | everybody | about 8 US dollars a month before tax (smallest one at Hetzner, November 2026) | the same program |
| Steam | everybody who has Steam, no consoles | none | see docs/ROADMAP.md; ends crossplay if it is the only way |

## Proposal

1. **The server that introduces the players**, at home over IPv6. One program of this repository that anybody can run.
2. **The relay** in the same program, only for those who do not get through to each other. It cannot read the packets.
3. **Players with IPv4 only.** Two things are missing, because the server at home cannot be reached over IPv4:
   - *Reaching the server:* a provider that takes web requests over IPv4 and passes them on to an IPv6 address. Cloudflare does that without charge for
     plain HTTP on port 80 as well, also for WebSockets. The game would need no TLS: what it says is sealed with the server's key, as between players.
     To be tried first: that it really works with a server that has IPv6 only. Its documentation does not say so outright.
   - *Learning the own outer address:* a STUN server, of which there are public ones. It sees the player's address and nothing else.
   - A player with IPv4 only and a host with IPv6 only never come together directly. That needs a relay with both, so a rented server.
4. **The rented server** only if it turns out that too many are left over. Only the address in the settings changes then.

## One code for the address and the key

A guest cannot know yet whether the key in an offer is really that of the host (docs/NETWORK.md). Both questions, where the game is and whether it is the
right one, have the same answer: the host gives its friends a **code** such as `K7QM-2XPA-9RTD-4HWE`.

- The code is the beginning of the hash of the host's public key, 80 bits in 16 characters without those that look alike. Nobody can make another key with the same code.
- The guest asks the server for this code and gets the address and the key. If the key does not fit the code, the game does not connect. So nobody has to
  trust the server either, nor anybody on the way.
- Without a server it goes behind the address: `/address NAME#K7QM-2XPA-9RTD-4HWE`.
- In the local network everything stays as it is: the list shows the games, and no code is needed.

Who plays with somebody over the internet shows them the own address; that is so with every direct connection. The server sees the addresses of those who ask it.

## The list of public games

Decided by the user on 2026-12-28: "Internet" in the menu shows all games that are open at the server, and every game opened there is in that list. It needs no code and no page that retail does not have.

- The host tells the server its name, the number of players and the sum of its race data. The list has that and the code of each game, but no addresses
- Who chooses a game goes on with its code as above. So only then the two see each other's address, and the key is checked as with a friend's code
- When the race begins or the host locks the game, it leaves the list
- Anybody can join a public game; there are no names or passwords to keep somebody out except by locking the game

Still to be decided, for games with a code: whether to do it like this, and whether a computer keeps its code or gets a new one for each game.
