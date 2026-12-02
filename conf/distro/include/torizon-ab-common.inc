# Torizon OS A/B (no OSTree) — shared distro foundation for BOTH updater
# backends (SWUpdate and RAUC).
#
# The including distro conf (torizon-ab.conf / torizon-ab-rauc.conf) sets
# DISTRO, DISTRO_NAME, the DISTROOVERRIDES backend token, TORIZON_AB_UPDATER,
# any backend DISTRO_FEATURES, and the WKS_FILE (the A/B disk layout differs by
# backend: SWUpdate addresses slots by ext4 FS label, RAUC by GPT PARTLABEL).
#
# Reuses the Torizon common foundation (tune, systemd, users, aktualizr fork,
# versioning) but deliberately does NOT require sota.conf.inc, so OSTree is
# never pulled in; the update stack is re-added explicitly in the image recipe.

require conf/distro/include/common-torizon.inc

# Distro-specific override so recipes can use ':torizon-ab' for content shared
# by both backends. The backend-specific token (':torizon-ab-swupdate' /
# ':torizon-ab-rauc') is appended by the including distro conf.
DISTROOVERRIDES .= ":torizon-ab"

# Which updater backend this distro builds. Recipes can branch on it; the
# canonical selector for overrides is the DISTROOVERRIDES token above.
TORIZON_AB_UPDATER ?= "swupdate"

# ---------------------------------------------------------------------------
# Remove every OSTree/TEZI image-assembly class that common-torizon.inc and
# base-distro.inc pull in, keeping the image pipeline plain (wic + ext4 rootfs).
# ---------------------------------------------------------------------------
IMAGE_CLASSES:remove = "image_type_common_torizon image_type_torizon image_types_ostree image_types_ota image_repo_manifest image_type_tezi"

# imx8mp's machine conf appends teziimg (+ image_type_tezi, removed above).
IMAGE_FSTYPES:remove = "teziimg"

# meta-toradex-bsp wrynose-8.0 dropped the device-tree-overlays-* recipes (the
# overlays now come from the kernel tree). meta-toradex-security and
# meta-torizon-bsp still carry bbappends for them, which no longer parse. Mask
# those; drop this once upstream Torizon builds on wrynose-8.0 or later. (Set
# here, not in layer.conf: local.conf resets BBMASK after the layer confs.)
BBMASK += "/meta-toradex-security/dynamic-layers/meta-toradex-bsp/.*/device-tree-overlays-(imx|mainline)_%\.bbappend"
BBMASK += "/meta-torizon-bsp/dynamic-layers/meta-toradex-bsp/meta-toradex-ti/recipes-kernel/linux/device-tree-overlays-ti_%\.bbappend"

# base-distro.inc points this at the OSTree initramfs; use our plain one.
INITRAMFS_IMAGE = "initramfs-torizon-ab-image"
INITRAMFS_IMAGE_BUNDLE = "0"
INITRAMFS_FSTYPES = "cpio.gz"

# The OSTree 'stateless-system' feature is meaningless for a plain A/B ext4
# rootfs; persistent state lives on the data partition (mounted over /var).
DISTRO_FEATURES:remove = "stateless-system"

# meta-rauc warns unless DISTRO_FEATURES contains 'rauc'. That feature only turns
# on meta-rauc's own busybox/curl/packagegroup-base/linux-yocto tweaks: the RAUC
# variant adds what RAUC needs itself (squashfs fragments per kernel recipe), and
# the SWUpdate variant does not use RAUC at all, so the warning is just noise.
SKIP_META_RAUC_FEATURE_CHECK = "1"

# ---------------------------------------------------------------------------
# Image output. ext4.gz is the per-slot rootfs payload on all machines.
# x86 (GRUB/EFI) also builds the flashable A/B wic (WKS_FILE set per backend).
# ---------------------------------------------------------------------------
IMAGE_FSTYPES = "ext4 ext4.gz"
IMAGE_FSTYPES:append:genericx86-64   = " wic wic.bmap"
IMAGE_FSTYPES:append:intel-corei7-64 = " wic wic.bmap"

# (SWUpdate on U-Boot / i.MX now builds a flashable wic, like RAUC -- see the
# WKS_FILE / IMAGE_FSTYPES in torizon-ab.conf. The old Phase-1 tar.bz2 output is
# no longer needed.)

# Stable identifiers for the A/B slots, data and boot partitions. SWUpdate
# addresses slots by the ext4 FS label (ROOTLABEL_*); RAUC by GPT partition
# label (PARTLABEL_*). Both are written by the WKS so a single layout serves
# either backend.
TORIZON_AB_ROOTLABEL_A ?= "otaroot_a"
TORIZON_AB_ROOTLABEL_B ?= "otaroot_b"
TORIZON_AB_DATALABEL   ?= "data"
# (No TORIZON_AB_BOOTLABEL: the boot-partition label differs per machine — "efi"
# on x86, "boot" on am62p, none on imx8mp — and nothing consumes it. Any code
# that needs the boot label should take it per-machine from the wks, not from a
# shared x86-flavoured default.)
TORIZON_AB_PARTLABEL_A ?= "rootfs_a"
TORIZON_AB_PARTLABEL_B ?= "rootfs_b"

# A/B disk layout sizes in MiB, used by the .wks.in files: the boot partition,
# EACH rootfs slot, and the data partition (which grows to fill the disk on
# first boot, so its size here is only the minimum). The slot size also caps the
# rootfs image (IMAGE_ROOTFS_MAXSIZE in torizon-ab-base.inc): the ext4 payload an
# update writes into a slot must fit in it. The defaults fit the 8 GB+ eMMC of the
# Verdin SoMs; smaller disks override them per machine.
TORIZON_AB_BOOT_SIZE ?= "128"
TORIZON_AB_SLOT_SIZE ?= "1536"
TORIZON_AB_DATA_SIZE ?= "1024"
# x86 (QEMU / disk images): roomy slots, the rootfs carries all of linux-firmware.
TORIZON_AB_SLOT_SIZE:genericx86-64   = "4096"
TORIZON_AB_DATA_SIZE:genericx86-64   = "4096"
TORIZON_AB_SLOT_SIZE:intel-corei7-64 = "4096"
TORIZON_AB_DATA_SIZE:intel-corei7-64 = "4096"
# Colibri iMX6: 4 GB eMMC (about 3.6 GiB usable). 128 + 2 x 1280 + 512 MiB =
# 3.1 GiB; the ARM rootfs is about 0.6 GB, so a slot holds its 1.5x ext4 image.
TORIZON_AB_SLOT_SIZE:colibri-imx6 = "1280"
TORIZON_AB_DATA_SIZE:colibri-imx6 = "512"
