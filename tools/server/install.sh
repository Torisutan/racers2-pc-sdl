#!/bin/bash
# sudo tools/server/install.sh PROGRAM -- installs the server for games over the internet on a Linux computer with systemd, or a newer PROGRAM (docs/SERVER.md).
# sudo tools/server/install.sh --remove -- takes all of it away again, but leaves /etc/racers2-dns.conf
set -eu
[ $# = 1 ] || { sed -n '2,3s/^# //p' "$0"; exit 1; }
[ "$(id -u)" = 0 ] || { echo "Only root can do that"; exit 1; }
units="racers2-server.service racers2-dns.service racers2-dns.timer"
if [ "$1" = --remove ]; then
    systemctl disable --now racers2-server.service racers2-dns.timer || true
    for unit in $units; do rm -f "/etc/systemd/system/$unit"; done
    rm -f /usr/local/bin/racers2-server /usr/local/bin/racers2-dns.sh
    systemctl daemon-reload
    exit
fi
from=$(cd "$(dirname "$0")" && pwd)
install -m 755 "$1" /usr/local/bin/racers2-server.new
mv /usr/local/bin/racers2-server.new /usr/local/bin/racers2-server     # also while the old one runs
install -m 755 "$from/racers2-dns.sh" /usr/local/bin/
for unit in $units; do install -m 644 "$from/$unit" /etc/systemd/system/; done
systemctl daemon-reload
systemctl enable racers2-server.service racers2-dns.timer
systemctl restart racers2-server.service racers2-dns.timer
sleep 2; systemctl --no-pager --lines=3 status racers2-server.service
