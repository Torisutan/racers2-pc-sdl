# The network protocol of the port

Retail used DirectPlay, and its network game was never finished (docs/BUGS.md), so there is nothing to be compatible with. This is the port's
own protocol, the same on every system: UDP over IPv4 or IPv6, at most 1192 bytes per packet (1200 through the relay), no structure as it is in memory. Whoever changes it
raises `NET_PROTOCOL` in `include/NetConnection.h`.

All numbers are unsigned with the highest byte first. Byte positions count from the start of the packet.

## Header, the same for every packet

| Byte | Content |
|---|---|
| 0, 1 | `L`, `R` |
| 2 | version of the protocol, at present 8 |
| 3 | kind: 0 data, 1 the connection ends, 2 search, 3 offer, 4 refused, 5 open, 6 answer, 7 to 14 with the server for the internet, 15 hello, 16 to 18 the relay, 19 to 21 the list of public games |
| 4–7 | number of the connection, or of the search |

The one who joins chooses the number at random. It tells an old connection from a new one of the same player, and packets of strangers from
those of the connection. Packets with an unknown kind or another number are ignored. The
header and the packets of the kinds 2 and 4 stay the same in all versions, so that an old and a new one can tell each other that they do not fit.

## How a connection begins (kinds 5 and 6)

Nobody on the way can read or change what is said in a connection. The two agree on keys with `Noise_NK_25519_ChaChaPoly_BLAKE2b`
(https://noiseprotocol.org/noise.html), in `include/NetCipher.h`. The host makes a new pair of keys for each game and its offer has the public one. Both add
a random key of their own for each connection.

| Kind | Sent by | Behind the header |
|---|---|---|
| 5 open | the one who joins, every 250 ms until the answer comes | the first message of the handshake without content, 48 bytes. Its prologue is the 8 bytes of the header of this packet |
| 6 answer | the host, to each open packet, always the same bytes | the second message without content, 48 bytes |

- An answer that does not fit is ignored: the right one may still come. The host ignores an open packet made with another key.
- After its answer the host sends nothing until a sealed packet has come, because anybody can write a wrong sender on an open packet.
- What this does not say: whether the key in the offer is really that of the host. Somebody who can change packets on the way could
  put in their own. See docs/INTERNET.md.

## Sealed packets (kinds 0 and 1)

| Byte | Content |
|---|---|
| 8–15 | counter: 0 for the first sealed packet of this side, one more for each. It is the nonce |
| from 16 | the content, encrypted with ChaCha20 |
| last 16 | the tag (Poly1305) over bytes 0 to 15 and the content |

A packet with a wrong tag is ignored, and so is one whose counter has come already or is 256 or more behind the highest. Neither counts as a sign of life.

## Data (kind 0)

The content. From here on bytes count from its start.

| Byte | Content |
|---|---|
| 0, 1 | the sure part that is expected next: all before it have come |
| 2–5 | bit n (0 = the lowest) is set if the part `expected + 1 + n` has come already |
| from 6 | any number of parts, also none |

A part:

| Byte | Content |
|---|---|
| 0 | 0 = may get lost; else 1 (sure), + 2 for the first and + 4 for the last piece of a message |
| 1, 2 | its number; the two sorts count separately, both from 0, and start again after 65535 |
| 3, 4 | number of bytes that follow, at most 512 |

- **Sure** messages arrive once and in order. They are cut into pieces of 512 bytes, at most 2048 bytes in all. At most 32 parts are on
  their way. A part without confirmation is sent again after the smoothed round trip plus
  its variation if any behind it have come, else plus four times its variation, from the second time on after twice as long. These
  times are never less than 50 ms or more than one second. A number stays the same when a part is repeated.
- Messages that **may get lost** consist of one part, arrive once at most and possibly late. That is right for the inputs: each names the
  step it belongs to, so a late one is still of use, and nothing waits for a lost one.
- If a packet contains a part that is not allowed, all of it is ignored. Pieces in the wrong order or a message that is too long end
  the connection.
- Who has nothing to say sends a packet without parts after 500 ms. Who hears nothing for too long takes the connection as lost.

## End (kind 1)

Without content, the same packet sent three times without confirmation. If all three get lost, the other side notices the silence.

`tools/nettest` has the contents byte by byte and seals and opens them with a side made by hand; every system has to write and read exactly these.

## A game (`include/NetSession.h`)

Every player has one connection, to the host. The host passes on what the players send each other, so only the host has to be reachable.

- **Search** (kind 2): only the header with a random number, once a second to everyone in the local networks and to the
  own computer, ports 2302 to 2305. A host takes the first of these that is free.
- **At an address**: with `/address NAME` or `/address NAME:PORT` the search goes only to this computer, without a port to 2302 to 2305. NAME is a name, an
  IPv4 address or an IPv6 address; the last one with a port in brackets, `[2001:db8::1]:2302`, and one that begins with fe80 with the network of this
  computer, `fe80::1%eth0` (on Windows its number, `%10`). If a name has several addresses, all are asked and the first answer counts. The computer does not have to be in the local network, but its firewall or router has to let the packets through. The name is looked up once, when
  the search begins.
- **Where answers come from**: a computer can have several addresses. Whoever gets a packet answers from the address it came to, not from one that the
  system chooses, because a firewall at the other side may let in only that one.
- **Offer** (kind 3), the host's answer with the number of the search: 4 bytes number of the game, 4 bytes sum of the race data, 1 byte
  players, 1 byte most players, 32 bytes name with zeros behind it, 32 bytes public key of the host. A game that has been found is also asked
  directly from then on, because Wi-Fi and VPNs often lose broadcasts. If it has not answered for 6 seconds it is taken off the list. The address is changed if nothing has come
  from it for 2.5 seconds but from another one of the same game: with a VPN only one of them may work.
  A host that takes nobody at the moment does not answer.
- **Another version**: search, refused and an offer up to its name keep their form in every version; what comes behind the name may change. So games of another version are in the
  list too, and who wants to join one hears why that does not work.
- **The version** goes up when a packet or a message changes, and also when the port calculates a race in another way than before.
- **The sum of the race data** (`src/network/RaceDataSum.cpp`) is made of the names and contents of all files of the game with the endings WRL, TDF, MD2, BCD, CCD, BSA,
  BSB and TXT, except those in the folders HUD, TEXT and FRONTEND. Languages, textures and sounds are not in it. It is the same on every system.
- **Joining**: an open packet with an unknown number begins a connection, whose first message has to be a join. If the host has another connection to the same
  address, that one ends when the new one has joined, not before: otherwise a forged open packet could throw somebody out.
- **Refused** (kind 4) with the number of the connection, 1 byte why: 1 full, 2 nobody can join at the moment, 3 another version of the
  protocol, 4 other race data. This packet is not sealed, so it only counts while joining.

The messages inside a connection between a player and the host:

| First byte | Then | Sent by | Content |
|---|---|---|---|
| 1 | 4 bytes | player | join, always the first one: sum of the race data |
| 2 | 2 bytes | host | welcome, and the player's own number |
| 3, 4 | 2 bytes | host | this player is in the game; 4 = it is the host |
| 5 | 2 bytes | host | this player is gone |
| 7 | 2 bytes | server | comes before the welcome: this is a room |
| 8 | 2 bytes | first player, server | 1 = nobody can join any more, 0 = they can again |
| 9 | 2 bytes | first player, server | this player has to go |
| 10 | 2 bytes, 32 bytes | first player, server | 1 = the game is for everybody and in the list; its name |
| 6 | 2 bytes, message | both | to the host: for whom, 0 = all others; from the host: from whom. Then a message of the game |

The queue of a connection has room for 64 parts. The host, or the server in a room, keeps what does not fit for each player, up to 32 KB, and sends it as soon as there is room. So
somebody who is silent for up to 20 seconds in a race gets everything afterwards, in its order. If it is more, the connection ends, because the player would know less than the others.

Sure messages are for what happens now and then, not for something in every step. Before the host kept them, this was measured with eight players and delays of 5 to 150 ms: two or three
a second from each were fine even if 25 % of the packets got lost; with 20 a second, players dropped out in half of the games at 2 % and in all at 10 %. The game sends its inputs as
messages that may get lost.

### Rooms on a server (`include/NetRooms.h`)

A server can be the host of a game without being a player. It then has the number 65535. The players join as with any other host, and 3 and 4 say who chooses the races: the first one, and if that
one leaves, the next. This player locks the room, sends others away and names the game with 8 to 10; the server ignores these from anybody else. A message of the game to 65535 is for the server alone.

- All rooms of a server have the same port. Who wants to go into one asks for its code (kind 11), and ten zeros are the code of any free room. The answer (kind 13) is 4 = a room, its public key, and
  4 bytes: the number that the connection has to have. It is good for 10 seconds, from the address that asked. An open packet with another number gets no answer.
- One address, or one IPv6 network, can have 4 free rooms at a time on hold.
- A room without a name is not in the list. An empty one gets a new key, so its old code leads nowhere.
- Before a race the first player sends 134: 4 bytes number of the race, 1 byte number of places, for each 2 bytes the player and 1 byte whether they take part. From then on the server closes the steps as a
  host does. It reads none of the other messages of the game. A race is over for it when nobody has sent inputs for 10 seconds.
- If the first player leaves, the next one goes on from the same point: in the lobby, while the race loads, in the race or at the results. All tell the new one again whether they are ready (5) or have finished (6).
- With "Internet" in the menu the game takes a room for a new game. If the server has none, does not answer for 3 seconds or is older, this computer is the host as before.

## The server for games over the internet (`include/NetServer.h`)

It introduces players to each other, see docs/INTERNET.md. The program is `tools/server` and listens on port 2310. Its packets have the header of all others, with a random number that the
one who asks chooses. Their form is the same in all versions of the game, and an answer has the version of the question.

An address is 18 bytes: 16 as in IPv6, IPv4 as `::ffff:a.b.c.d`, then the port. The code of a host is the first 10 bytes of BLAKE2b with 32 bytes of result, the
key `LR2 host` and the public key of the host as content.

| Kind | From, to | Behind the header |
|---|---|---|
| 7 sign in | host, server | public key of the host, 16 zeros |
| 8 check | server, host | the first message of the handshake as from a guest, 48 bytes; its prologue is the header of this packet |
| 9 proof | host, server | public key of the host, the second message of the handshake, 48 bytes. Only who has the secret key can make it |
| 10 signed in | server, host | 1 byte answer (0 yes, 3 full), the address the host has from outside |
| 11 ask | guest, server | 10 bytes code, 16 bytes cookie, 32 zeros |
| 12 cookie | server, guest | 16 bytes, if the cookie was not the right one: the guest asks again with this one |
| 13 found | server, guest | 1 byte answer (0 yes, 1 unknown, 2 only over the other one of IPv4 and IPv6, 4 a room on this server), public key of the host, its address; what is not known is 0 |
| 14 guest | server, host | the address of a guest who has just asked. The number is that of the last sign in |
| 16 ask for a relay | guest, server | as kind 11 |
| 17 relay | server, guest | 1 byte answer (0 yes, 1 unknown, 3 no room or no relays here), 4 bytes: number of the relay |
| 18 relayed | both, server, both | a whole packet between guest and host with its own header. The number of the outer header is that of the relay |
| 19 game | host, server | the game for the list: 4 bytes sum of the race data, 1 byte players, 1 byte most players, 32 bytes name. The number is that of the last sign in; no answer. All zeros: not in the list any more |
| 20 ask for the list | guest, server | 16 bytes cookie, 4 bytes sum of the race data, 765 zeros |
| 21 list | server, guest | 1 byte number of games (at most 16), for each 10 bytes code, 1 byte version of the protocol and the 38 bytes of kind 19 |

- A host signs in again every 20 seconds, over IPv4 and over IPv6 for itself. After 60 seconds without that the server forgets it.
- Anybody can write a wrong sender on a packet. So the server keeps nothing and tells nobody anything until the sender has shown, with the proof or the cookie, that it
  gets what is sent to its address. No answer is larger than the question. Proofs and cookies are good for 30 to 60 seconds.
- From one IPv4 address or one IPv6 network (64 bits) come at most 16 hosts and 10 questions a second, 40 at once. There is room for 1024 hosts.
- The list: a host with a public game sends kind 19 every 5 seconds and whenever something changes; after 20 seconds without it the game leaves the list. A guest asks every 3 seconds.
  Games that the guest can join (same version, same race data, not full) come first. The list has no addresses: only who asks for the code of one game gets that of its host, and the host then
  gets the guest's.
- When the host hears of a guest (kind 14), it sends 10 packets of kind 15 (hello, only the header, number 0) there, one every 200 ms. They open the host's own router
  and may get lost. If one arrives from another port than the server has named, the guest searches there as well.
- The guest searches (kind 2) at the address once a second and asks the server again every 3 seconds until it has joined. From then on the server is not needed, except for the relay. All of
  that and the game itself goes through the same socket, because the routers let in only what comes back to the same port.
- The relay: if the game has not been found 4 seconds after the server has named the host, or if one has only IPv4 and the other one only IPv6, the guest asks for a relay.
  For its session that is one more address where it searches. The way that answers first is used and stays. A host has nothing to do for it: it answers
  a packet of kind 18 with one, to the server.
- The server passes a relayed packet on as it came, from the guest to the host or the other way round, and ignores those of anybody else. It cannot read
  them, because the connection inside is encrypted between the two. If the host signs in from another address or port, its relays go there. A relay ends 30 seconds after the guest's last packet.
- Limits of the relay: 100 kilobytes per second for each guest, 1000 for all together (the second argument of the program, 0 = no relays), 16 guests from one address or
  network, 256 altogether. What is too much gets lost. Measured: each guest needs 11 kilobytes per second in a race of two and 18 in one of eight, both directions together.
- The guest has to compare the key with the code. The host sends to a guest's address only if number and sender of the packet are right.

## The messages of the game

`include/NetMessages.h` has the structures as the game uses them, `src/network/NetMessages.cpp` the table for their form on the way: one
byte for the kind, then all members in the order of the structure, each with its own size and the highest byte first. A float is sent as
its 32 bits. `tools/gametest` has every message byte by byte. The numbers in the structure are those of retail.

| First byte | In the structure | Bytes | Content |
|---|---|---|---|
| 1 | 1 | 49 | chat line, 24 characters of 2 bytes |
| 2 | 2 | 765 | car: bricks, ?, wheels, box (6 floats), 36 × (place, block, rotation), only to one? |
| 3 | 3 | 21 | figure: head, face, torso, legs, only to one? |
| 4 | 4 | 25 | name, 10 characters of 2 bytes, only to one? |
| 5 | 0x0c | 5 | level loaded (to the host) |
| 6 | 0x0e | 5 | all have finished (to the host) |
| 7 | 0x15 | 5 | prepare the race |
| 8 | 0x16 | 197 | start: mode, world, track, laps, players, order of 8, league (number, 3 × 10), input delay, time, catch-up, computer drivers, their strength (0 to 2). The input delay is always 0 since version 8 |
| 9 | 0x17 | 5 | sync pulse |
| 11 | 0x1b | 5 | the end, back to the lobby |
| 12, 13 | 0x1c, 0x1e | 5 | next race, the same race again: bit n is set if the car with number n still has its player |
| 14 | 0x29 | 5 | send again: 1 name, 2 car, 4 figure |
| 15 | 0x100 | 197 | the race the host has chosen, form as in 8, without players, delay and time; again after each change |
| 16 | 0x101 | 5 | answer to 7 (to the host) |

A message of another length or with an unknown first byte is not read. 10, 130 and 131 were in use up to version 7. 132 and 133 belong to the race, see "The race".

Different from retail, whose network game cannot be reached: it sent the structures as they are in memory, and in the start of a race
without a league whatever happened to be in the league's tables. Here those are 0.

## The lobby (`src/network/NetworkReceiver.cpp`)

- A new player sends name, car and figure to everyone, with "only to one?" = 0. Everyone who gets such a part answers with their own to that
  player alone, with 1, so that it goes no further. The host adds the race it has chosen (15).
- A part that is missing when the race is prepared is asked for with 14, every two seconds of the game and at most once in a real second.
- A part with a value that is not allowed is left out, as if it had not come. Places in tables have to be inside them, a car has 1 to 36 bricks, and
  positions are real numbers of at most 1000. The race may only come from the host.
- In names and chat, everything outside the letters 32 to 255 becomes a "?", and so does "~", which begins the code of a picture. In front of a
  chat line stands the name from the sender's record, whatever the line says.
- What does not belong to the state of the game is left out.
- "Track" (host) and "Garage" (everybody) in the lobby open the pages with which the choices were made first. The new data go to all others with the messages 2, 3 and 0x100. This is possible until the
  host starts: each player answers the first message of the start, the host waits for these answers, and the server keeps the order, so all have the same cars when the race loads. Who is still on
  such a page or in a builder then comes back to the lobby with the last choice. An unfinished car goes into a free place of the garage (`src/network/NetworkGarage.cpp`).
- "Race options" in the lobby of the host: 0 to 15 computer drivers (at most 16 cars together with the players), their strength, the catch-up and the laps. The lobby shows them
  to everybody. A battle has none of them, and in a league each race has its own laps. Retail has no options for a network race.

Different from the senders of retail: a chat line has to arrive (retail lets it get lost), and message 15 is new.

## The start

1. The host lets nobody in any more and sends 7. Everyone answers at once with 16; the host measures how long that takes. Who has only just come
   sends its name, car and figure now.
2. Everyone asks for the data of the others that is missing, then says 5, "ready".
   The host waits 10 seconds for the data of all, and then 10 more until all are ready. After that it ends the connection of those who are late or whose data
   are not allowed, and the others start without them. If nobody else is left, the host is back in the open lobby. Retail waits for ever.
3. When all are ready, the host mixes the places on the grid and sends 8.
4. Everyone checks the start: the race, 1 to 8 different players who are all known and complete, oneself among them. Who finds it wrong leaves the game.
   The racers get the order of the message on every computer, and the random numbers begin with the time in it.
5. The level loads, and everyone says 5 again. A car with a block that is not on the list, or whose last brick is not the only chassis, becomes the first
   car of the game on every computer, because all have the same list and the same cars. The loading screen keeps the connections going meanwhile, so
   it may take longer than the 10 seconds after which a silent player counts as gone.

The computer drivers stand behind the players in the order, up to 16 cars in all and none in a battle. Every computer calculates them itself. Car, figure
and difficulty follow from the world and the place, as without a network, and nothing of them is sent in the race. Their name in the results is that of the
figure. The host asks for them with `/cars` or `/racers`, the number of all cars.

The detail of the graphics changes the race too: fewer boulders below 5, objects missing at 1. A network race has all of them, whatever is set; only the
picture follows the setting.

The cheats that change the race (Martian, mirror, super speed) are switched off. The options of the host count, at present the catch-up.

Different from the sender of retail: message 16, the catch-up and the computer drivers in 8 are new, and each player has a delay of its own.

## The race

1. Whoever has loaded the level waits. When all have said 5, the host waits 5 more seconds, sends 9 and begins; the others begin when it comes.
   Somebody who leaves meanwhile is not waited for. If the host goes, the others begin without it, each alone.
2. The steps count from 0 when the race begins and only go up from there. Retail begins again at 0 after the picture of the start, and then inputs that are
   still on the way could not be told apart from new ones.
3. The host closes the steps, 30 a second, and waits for nobody. Everyone sends it the inputs of a step (132) so that they are there just before the step is
   closed. The host sends everyone the closed step with the inputs of all (133), and every computer calculates with exactly these.
   If the inputs of a player are missing, those of the step before count once more. After a second of that the car gets empty ones until the player is heard again.
   A button that was pressed in inputs that came too late counts once in the next step.
4. If a player leaves, the host marks the car in the next step that it closes, and from that step on the computer drives it, on all computers.
5. Without the host nobody hears of the others any more. The race goes on alone, the computer drives all others. A host that vanishes without a word is
   noticed after 10 seconds, and the race of the others stands still until then.
6. A car that has finished or is out belongs to the computer. Its player goes on sending inputs, empty ones.
7. Each computer sees by itself who has finished, and says 6 when all have. The host ends the race when it has heard that from everyone.
   From the last finish on the computers no longer wait for each other, so what the cars do behind the results may differ.

The camera and the arrow on the screen belong to the own car. Everything else is the same on every computer.

Different from retail: there everyone sends its inputs to all, and all wait for the slowest. So it was here up to version 7, too.

### The packets of the race

Both may get lost, and each goes out once more after 6 ms (`include/NetStepRace.h`).

| From | Content |
|---|---|
| player | 132, 4 bytes race, 4 bytes the first step that it has not got, 4 bytes step of the newest inputs, 1 byte number of inputs (1 to 4), for each 4 bytes (2 buttons, 2 axes), the newest first |
| host | 133, 4 bytes race, 4 bytes first step, 1 byte number of steps, then how early the player's inputs came: 1 byte whether that is known, 4 bytes step, 2 bytes milliseconds + 32768; then the steps |

A step: 2 bytes with 2 bits for each place, the lowest for the first one (0 no inputs, 1 in time, 2 those of the step before again, 3 the player has left), then 4 bytes inputs for each place with 1 or 2. A packet has all
steps that the player has not confirmed, as far as they fit into 480 bytes. Who is further behind gets the first ones and in the next packets those behind them, up to four packets' worth.
Measured with calculated networks: 3.4 kilobytes a second for each player in a race of two and 6.1 in one of eight, both directions together, without the headers of the connection.

### Somebody whose connection breaks

After 30 steps without inputs in time a place has 0 (no inputs), and all computers let the computer drive this car, with its inputs instead of the player's. It stays the car of the player, also for the finish. As soon as
inputs come in time again, the player drives. During a race a connection may be silent for 20 seconds (else 10), and 1024 steps are kept. Whoever comes back gets the missing steps and calculates them without waiting.

A computer that is too slow for 30 steps a second falls behind. It keeps what it has not calculated yet and takes no more than 1024 such steps. If it does not catch up, whoever
closes the steps takes it as lost after another 1024, and it goes on alone. If it is the host, the race waits for it. `game.log` says every 30 seconds how many steps a computer is
behind, if it is more than a second.

### The delay of the inputs

Each player has a delay of its own, in milliseconds and not in steps (`cStepClock` in `include/NetSteps.h`). Who is near does not wait for who is far.

- A step is calculated when it has usually come: of the last 64 only 2 may have come later. The clock of the race moves there by an eighth of the difference in
  each step, so nothing jumps in the picture. Only a difference over 100 ms is made up for at once.
- The inputs go out so early that they have usually arrived 8 ms before their step is closed; the host says how early they came. Here 5 of 64 may be later, because that
  costs little: the inputs before count once more, and no press is lost.
- Both times grow by at most 4 ms in a step. They shrink by 1 ms every four steps after three calm seconds, and faster when they are over 30 ms too long.
- A thread takes the packets when they come, closes the steps and reads the keys right before they are sent, whatever the picture is doing.

`game.log` says how long the delay is, and how often and how long the game has waited for its own connection.

### The menu during the race

Escape opens the menu of the pause, but the race goes on: nobody can stop it for the others. While it is open the own car gets empty inputs, which are sent as all others,
so the others need to know nothing of it. It closes by itself when the race ends. Who leaves in it closes the connection, and the others go on as in
points 4 and 5 above. A guest who has finished can leave here too, while it waits for the others or for the host.

## After the race

The host chooses in its menu, and the others see the results until its message comes. Nothing of it counts before the race is over.

- The same race again (13), or the next one of a league (12; if there is none, it is the end). The host sends who is still there, because it alone knows. The cars
  of the others who have left are driven by the computer from the beginning, the places on the grid stay. A track that is still there is not loaded again. Everyone says 5
  as after loading, and it goes on as in "The race".
- The number of the race, at first the time in 8, goes up by one. The random numbers begin with it, and packets (132, 133) of another race do not count.
- The end (11). All go back to the lobby and stay together, the data of the others are still known, and the host lets new players in. A guest without
  its host goes back to the list of games.

Different from retail: the number of the race in 132 and 133 and the players in 12 and 13 (retail always sends 1).

### Trying it without the menu

`/host N /demo M` opens a game and starts race M (0 to 4) when N players are there. `/join` takes part in the first game that it finds. `/car N` is the car,
`/drive 2` makes it a league of three races, `/drive 3` a battle. `/autodrive` drives the own car, fights in a battle and presses the keys that are
needed. `/after 105` is what the host then chooses, one digit for each race: 1 the same again (not offered in a league), 0 the next one, 5 the end. `/laps N` is the number of laps,
`/later N` that from the second lobby on, and `/more N` the number of players that the host waits for there. With `/statehash FILE` each copy writes a number for the state after every step, and they have to be the same from the last
step 0 on, but if packets get lost not in the last steps: a copy that is done can no longer send them again. More copies on one computer need `/multi`.
