# usermount's D-Bus handler mounts every filesystem udisks announces, ignoring
# both /etc/usermount/ignorelist (only usermount-mounter reads it) and the
# UDISKS_IGNORE udev property. On a slow boot it mounted the inactive A/B slot
# under /media after our ignore-list service had run, and a plain `rauc install`
# then failed with the slot busy. Skip devices udisks marks HintIgnore.
FILESEXTRAPATHS:prepend := "${THISDIR}/files:"
SRC_URI:append:torizon-ab = " file://0001-Do-not-mount-devices-that-udisks-is-told-to-ignore.patch"
