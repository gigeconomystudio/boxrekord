#!/bin/sh
# Install the system files rekordbox-under-Proton needs. Run as root.
set -e
D="$(dirname "$0")"
install -Dm644 "$D/60-pioneer-dj.rules" /etc/udev/rules.d/60-pioneer-dj.rules
install -Dm644 "$D/61-rekordbox-usb-storage.rules" /etc/udev/rules.d/61-rekordbox-usb-storage.rules
install -Dm644 "$D/rekordbox-snd-seq-dummy.conf" /etc/modprobe.d/rekordbox-snd-seq-dummy.conf
udevadm control --reload
udevadm trigger --subsystem-match=hidraw
udevadm trigger --subsystem-match=block --action=change
modprobe -r snd_seq_dummy 2>/dev/null || true
