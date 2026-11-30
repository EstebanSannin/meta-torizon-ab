# RAUC requires the target kernel to mount the bundle's squashfs image at
# install time. Add squashfs (+ decompressors) and loop support for the RAUC
# A/B variant on the Toradex upstream-based kernel (e.g. Colibri iMX6) — the
# counterpart of the linux-toradex-imx/-ti and linux-yocto bbappends. Scoped to
# the RAUC distro so the SWUpdate variant is unaffected.
FILESEXTRAPATHS:prepend := "${THISDIR}/files:"
SRC_URI:append:torizon-ab-rauc = " file://rauc-squashfs.cfg"
