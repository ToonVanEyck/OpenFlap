#!/bin/bash
set -e
source /usr/local/share/openflap/environment.sh
if ! sudo -n avahi-daemon --check 2>/dev/null; then
    sudo -n avahi-daemon --daemonize --no-chroot ||
        echo "warning: avahi-daemon failed to start; *.local names will not resolve" >&2
fi
exec "$@"
