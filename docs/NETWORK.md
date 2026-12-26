# The network protocol of the port

Retail used DirectPlay, and its network game was never finished (docs/BUGS.md), so there is nothing to be compatible with. This is the port's
own protocol, the same on every system: UDP over IPv4, at most 1200 bytes per packet, no structure as it is in memory. Whoever changes it
raises `NET_PROTOCOL` in `include/NetConnection.h`.

All numbers are unsigned with the highest byte first. Byte positions count from the start of the packet.

## Header, the same for every packet

| Byte | Content |
|---|---|
| 0, 1 | `L`, `R` |
| 2 | version of the protocol, at present 1 |
| 3 | kind: 0 data, 1 the connection ends |
| 4–7 | number of the connection |

The one who joins chooses the number at random. It tells an old connection from a new one of the same player, and packets of strangers from
those of the connection. Packets with another version, an unknown kind or another number are ignored.

## Data (kind 0)

| Byte | Content |
|---|---|
| 8, 9 | the sure part that is expected next: all before it have come |
| 10–13 | bit n (0 = the lowest) is set if the part `expected + 1 + n` has come already |
| from 14 | any number of parts, also none |

A part:

| Byte | Content |
|---|---|
| 0 | 0 = may get lost; else 1 (sure), + 2 for the first and + 4 for the last piece of a message |
| 1, 2 | its number; the two sorts count separately, both from 0, and start again after 65535 |
| 3, 4 | number of bytes that follow, at most 512 |

- **Sure** messages arrive once and in order. They are cut into pieces of 512 bytes, at most 2048 bytes in all. At most 32 parts are on
  their way. A part without confirmation is sent again after the smoothed round trip plus four times its variation (50 to 1000 ms), then
  each time after twice as long, at most one second. A number stays the same when a part is repeated.
- Messages that **may get lost** consist of one part, arrive once at most and possibly late. That is right for the inputs: each names the
  step it belongs to, so a late one is still of use, and nothing waits for a lost one.
- If a packet contains a part that is not allowed, all of it is ignored. Pieces in the wrong order or a message that is too long end
  the connection.
- Who has nothing to say sends a packet without parts after 500 ms. Who hears nothing for too long takes the connection as lost.

## End (kind 1)

Only the header, sent three times without confirmation. If all three get lost, the other side notices the silence.

`tools/nettest` has packets byte by byte; every system has to write and read exactly these.
