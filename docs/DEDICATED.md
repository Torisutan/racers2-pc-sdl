# A server that runs the races

The plan of 2026-12-31. Asked for by the owner: a dedicated server in addition to peer to peer, "online/lan should be as solid and smooth as possible". Games between players stay as they
are for everybody without a server. The protocol of today is in [NETWORK.md](NETWORK.md), the server that only introduces players in [SERVER.md](SERVER.md).

## What is wrong with a player as host

- **All wait for the slowest.** If the inputs of one player are missing, the race stops for everybody until they are there. A Wi-Fi that stands still for 200 ms stops eight computers.
- **All have the delay of the slowest.** One player with 150 ms makes the controls late for seven with 20 ms.
- The connection and the computer of the host count for everybody, and everything between two guests goes there first, with a picture in between.
- If the host leaves, each goes on alone against the computer. Nobody whose connection broke can come back.

## What others do

| Who | What | Source |
|---|---|---|
| Factorio | Began peer to peer and gave it up: "No defence from lag spikes of individual players". The server decides which inputs belong to a step and does not wait for one with a lag spike; the clients take it as it is. Inputs that come late are not lost, they count in a later step | [147](https://factorio.com/blog/post/fff-147), [302](https://factorio.com/blog/post/fff-302) |
| Factorio | The server and each client agree on a delay of their own, looked at every 5 seconds. Who joins gets the state, then all inputs since, and catches up as fast as possible; the others notice nothing. One mistake: a client that had to catch up sent 400 steps at once and filled the server's line | [149](https://factorio.com/blog/post/fff-149), [302](https://factorio.com/blog/post/fff-302) |
| Photon Quantum | After a tolerance the server closes a step and replaces the inputs that are missing. It tells each client how far ahead to be | [settings](https://doc.photonengine.com/quantum/current/manual/config-files) |
| Gaffer on Games | Inputs over UDP, in each packet all that the other side has not confirmed; so nothing has to be sent again. At most 4 steps for a picture to catch up | [lockstep](https://gafferongames.com/post/deterministic_lockstep/) |
| Iron Curtain (a design, not a game that is out) | A step ends at a deadline, late inputs are left out: "Game never stalls for honest players". The deadline grows after 2 % late ones and shrinks only after a long good time | [timing](https://iron-curtain-engine.github.io/iron-curtain-design-docs/netcode/sub-tick-timing.html) |

None of the pages says how long to wait for a late player. That number has to come from our own measurements.

## Decided

1. **The server closes the steps and does not calculate the race.** Every 30th of a second it takes the inputs it has of all players, gives them the number of the next step and sends them to
   everybody. Whoever is missing gets the inputs of the step before again. Only the server decides that, so all computers calculate the same.
   - It needs no game data, no graphics card and little processor: about a tenth of one core of a Raspberry Pi for six or seven players, measured while the
     games ran on the same Pi. 16 rooms take 5 MB of memory, 256 take 26 MB. So it can go into the server program there is already, and into its container.
   - What it cannot do: notice that somebody cheats by calculating. It compares the numbers for the state that all send now and then, and says who is alone with theirs.
2. **No press is lost.** A button pressed in inputs that came too late counts in the next step, as `TakeNewestData` does today.
3. **Each player has a delay of its own**: the way to the server and back, plus what its own network needs as a reserve against changes. Who is near does not wait for who is far.
   The client moves its clock slowly by fractions of a step, so that its inputs come just before the step is closed; nothing jumps in the picture.
4. **Packets carry everything that is not confirmed yet**, in both directions, up to a limit. A lost packet costs no time. What is too old is asked for by itself, in pieces, never at once.
5. **The same code in the host of a peer to peer game.** The part that closes steps (`cStepCloser`) knows nothing of sockets. The host uses it, too, in the thread that takes the packets, not with its
   next picture. So games in the local network and between friends also stop waiting for each other.
6. **Coming back.** The server keeps all inputs of a race: about 170 kilobytes for eight players in three minutes. Whoever has lost the connection gets them and calculates the race again without
   pictures; 900 steps take about 2 seconds on a PC. Until then the computer drives the car. The same way lets somebody watch.
7. **The first player in a room chooses the race** in the lobby of today; if that one leaves, the next. The menu keeps the pages of the original.
8. **Encrypted as today.** The server is one end of the connection, so it sees the inputs, cars and names of a race it runs, which it does not see with a game between players. SERVER.md has to say so.
9. **This is protocol 8.** Versions up to 0.1.0-beta.9 cannot play with it. So it all goes into one release, not into several.

## Steps

- [x] S1 `cStepCloser` (`include/NetSteps.h`) with tests: only calculation, the time comes from outside. In `nettest` with calculated networks, see "Calculated"
- [x] S2 The clock of the client (`cStepClock`): how far ahead it sends, and how it moves. In the same tests
- [x] S3a The packets and both sides without sockets (`include/NetStepRace.h`), for the server and the game alike
- [x] S3 Protocol 8 in the game, with a player as host. Raced against beta.9, see below; the state stays the same on all computers
- [x] S4 Rooms in `tools/server`: lobby, start, race, results, the next race. Raced with real copies without pictures on the Raspberry Pi; the first player left in the lobby, at ten moments around the loading, in
  the race and at the results, and the others went on with the same state
- [x] S5 Rooms in the list under "Internet"; the game asks nothing new of the player
- [x] S6 Coming back into a race. In a race a connection may be silent for 20 seconds instead of 10. After one second without inputs the computer drives the car on all computers, and the player takes over again after
  calculating what was missed: about 3 seconds for 16 on the Raspberry Pi with six copies at once. Checked with 5, 9 and 16 seconds, in a room and with a player as host; after 25 the player goes on alone
- [x] S6b A message while the own connection is silent. The step does not begin before its inputs are there, so the pictures go on meanwhile
- [ ] S6c Later, if somebody needs it: coming back after more than 20 seconds, or with the game started again
- [x] S7 Protection. A connection needs a number that only the address which asked has; four free rooms on hold for one address; wrong packets in `nettest`; a room whose players all vanish is free again.
  A server that is stopped says so: in a race all go on alone, in the lobby all get back to the menu. If it only vanishes, the same after 20 and 10 seconds
- [x] S8 Races for hours on the Raspberry Pi, with about 5 to 7 rooms in use at once (16 allowed): 150 of 150 with the same state in the last run. Docker, systemd, SERVER.md; `server-v0.1.0-beta.2`, then the game `v0.1.0-beta.10`

## How good it has to be

Four real copies on one computer, 1100 steps at real speed, one with a bad connection to the host and the others 5 ms each way. The state was the same on all in every race.
The delay is that at the end of the race.

| | Player as host, beta.9 | Goal | Protocol 8, player as host |
|---|---|---|---|
| One stands still for 220 ms every 7 s | all wait, 613 to 647 ms in all | the other three wait 0 ms | the other three 0 to 6 ms, the one itself 686 ms |
| One has 75 ms each way | 133 ms delay for all | the others as if that one were not there | host 11 ms, near ones 23, the far one 171 |
| One has 20 ms each way and 2 % loss | 67 ms delay for all, 163 to 187 ms waited | no wait, at most 1 of 1000 inputs replaced | host 11 ms, near ones 23, the one itself 58; nobody waited more than 6 ms. Replaced inputs not counted |
| The host leaves | each alone | with a server: nothing happens | each alone; if it vanishes without a word, after 10 s |

The far one pays for it: its inputs go to the host and back before they count, in beta.9 they only had to reach the others.

### Calculated

`nettest`, three minutes each, no real network yet. The delay is from the inputs to their step; the way is that in one direction.

| Player | Delay | Inputs replaced | Waits in all |
|---|---|---|---|
| 5 to 6 ms, while another one has 75 to 80 ms | 20 ms (the other one 168) | none | 0 ms |
| 2 to 5 ms, while another one stands still for 220 ms every 7 s | 18 ms | none | 0 ms |
| the one who stands still | 27 ms | 2.8 % | 5251 ms, of 5720 in which nothing got through |
| 20 to 24 ms, 2 % loss | 57 ms | 5 of 10000 | 457 ms, 34 at most |
| 20 to 40 ms, 10 % loss | 98 ms | 0.7 % | 1036 ms, 47 at most |

Each packet goes out once more after 6 ms. Without that, 2 % loss means 85 ms delay and 1.2 % of the inputs replaced: the inputs of the steps before are in each packet, but come a whole step later.
What is not covered: if a button is let go and pressed again while nothing gets through, the two presses are one.

## Not now

- **Calculating ahead and going back** (rollback): the own car would answer at once at any distance, but the state of a whole race would have to be stored and calculated again several times
  in each step. The original's code keeps its state in thousands of objects with pointers. First see how far the delay gets with S1 to S6; the pictures already run ahead by one step.
- A server that calculates the race itself against cheating: needs the game data on the server.
