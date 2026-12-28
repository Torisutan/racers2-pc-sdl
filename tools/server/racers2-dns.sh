#!/bin/sh
# Tells the DynDNS service this computer's IPv6 address if it has changed (docs/SERVER.md). It has to run on the server itself: a router would send its own address.
# racers2-dns.sh --show only says which address that is.
#
# /etc/racers2-dns.conf, only for root to read:
#   USER=...
#   PASSWORD=...
#   URL=https://dyndns.inwx.com/nic/update?myipv6=
set -eu
# Not the addresses for surfing, which change every day, but the one the firewall of the router is opened for. 2000::/3 is the internet.
address=$(ip -6 -o address show scope global -temporary -deprecated | awk '$4 ~ /^[23].*\/64$/ { sub("/64", "", $4); print $4; exit }')
[ -n "$address" ] || { echo "No IPv6 address"; exit 1; }
[ "${1:-}" != --show ] || { echo "$address"; exit 0; }
. /etc/racers2-dns.conf
last=${STATE_DIRECTORY:-/var/lib/racers2-dns}/address
[ ! -f "$last" ] || [ "$(cat "$last")" != "$address" ] || exit 0
# INWX only answers over IPv4, so the address is always in the URL. The password goes through a pipe, so it is not in the list of processes.
answer=$(printf 'user = "%s:%s"\n' "$USER" "$PASSWORD" | curl -sS --max-time 30 -K - "$URL$address")
case $answer in
    good* | nochg*) echo "$address" > "$last"; echo "The name has the new address" ;;
    *) echo "The DynDNS service says: $answer"; exit 1 ;;
esac
