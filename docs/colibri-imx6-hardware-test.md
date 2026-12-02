# Colibri iMX6 — first hardware test plan

Plan for the first on-device run of `colibri-imx6`, both backends. The port was
done from code only (see `uboot-rauc-porting.md`, "Example: colibri-imx6"); this
is where its assumptions get checked. Same milestones as the Verdins: M0 flash,
M1 boot slot A, M2 local A→B, M3 rollback (M4 cloud OTA reuses
`rauc-cloud-test.md` unchanged).

## Bench

- **Module:** a Colibri iMX6DL 512 MB (IT or not). Torizon drops the iMX6S 256 MB
  product IDs (0014, 0016) from its images; do not start with one of those.
- **Carrier:** Colibri Evaluation Board V3. Power and recovery are **manual**:
  someone at the bench presses recovery / power when asked. There is no
  `dahlia-ctl` here.
- **Serial console:** UART_A of the Eval Board (Linux `ttymxc0`), 115200 8N1,
  through a USB-serial adapter on the host. It is the only reliable channel for
  M0–M1; `tests/hardware/enable-access.sh` then adds SSH over it.
- **USB:** the Eval Board's USB OTG port to the host, for recovery flashing.
- **Images:** `build-colibri-imx6-{rauc,swupdate}/deploy/images/colibri-imx6/`:
  `torizon-minimal-ab-colibri-imx6.wic` (+ `.bmap`), `SPL`, `u-boot.img`
  (`u-boot-with-spl.imx`), and the payload (`.raucb` / `.swu`).

## M0 — flash

The boot ROM reads SPL from block 2 and U-Boot from block 138 of the eMMC
**boot0** partition; the A/B disk (GPT: boot, rootfs_a, rootfs_b, data) is the
eMMC **user** area. The U-Boot env sits near the end of boot0 (`-0x2200`) and the
Toradex config block in its **last sector**: never erase all of boot0.

**Option A — Toradex Easy Installer (recommended with a person at the bench).**
Recovery-boot Tezi for Colibri iMX6 over USB, install from a USB stick or a feed
with an `image.json` that:
- writes `torizon-minimal-ab-colibri-imx6.wic.zst` raw to `mmcblk0`;
- writes `SPL` (`dd seek=2`) and `u-boot.img` (`dd seek=138`) to `mmcblk0boot0`,
  as the stock Torizon Colibri iMX6 image does;
- product IDs from `TORADEX_PRODUCT_IDS` minus 0014/0016.
The A/B Tezi image class under work for i.MX8MP (`image_type_tezi_ab`) produces
exactly this once it covers `mx6dl-generic-bsp`; until then, hand-write the
`image.json` from the stock one.

**Option B — `uuu`, no Tezi (used on 2026-12-02).** Recovery-boot our own SPL and
U-Boot over USB, then write through U-Boot's fastboot. What the hardware needed:

1. Boot ROM SDP (`15a2:0061`): `SDP: boot -f u-boot-with-spl.imx` starts the SPL.
2. The SPL's own SDP gadget is `1b67:4fff`, bcdDevice 5.00 (uuu class `SPL1`), with
   no udev rule on the host: run this step as root. Send **`u-boot.img` 0x40 below
   its load address**, because the SPL jumps to the image in place without
   copying it (`f_sdp.c`); `-skipspl` would skip only the SPL, not its 68 KiB pad:
   `CFG: SDPV: -chip SPL1 -vid 0x1b67 -pid 0x4fff` →
   `SDPV: write -f u-boot.img -addr 0x177FFFC0` → `SDPV: jump -addr 0x177FFFC0`.
3. On a USB boot this U-Boot runs `sdp 0`, not fastboot (`CMD_USB_SDP` is on). On
   the console: Ctrl-C, then `env default -a; saveenv; fastboot usb 0` (resets a
   previous image's env; the config block is untouched).
4. Fastboot is `1b67:400f`: `CFG: FB: -vid 0x1b67 -pid 0x400f`, then
   `FB: ucmd mmc dev 0 0`,
   `FB: write -f image.wic -format "mmc write 0x14420000 @off @size" -blksz 512 -each 0x4000000`,
   `FB: ucmd mmc dev 0 1`,
   `FB: write -f u-boot-with-spl.imx -format "mmc write 0x14420000 0x2 @size" -blksz 512`
   (SPL at block 2, so `u-boot.img` lands at block 138). The partition config was
   already boot0 + ack (`mmc partconf 0` shows it); no change needed. 3.1 GiB takes
   about 9 minutes over USB 2.0.
5. uuu's `FB: done` does not end U-Boot's fastboot loop here: Ctrl-C on the
   console. **Do not `reset`** right after a USB recovery boot: the ROM comes back
   in recovery. Power-cycle instead.

After flashing, check the module's config block is intact (`cfgblock` prints the
module at the U-Boot prompt). If an old image left an env behind, run
`env default -a; saveenv` once at the prompt.

## M1 — boot slot A (serial console)

At the U-Boot prompt (stop autoboot once):
- banner shows U-Boot **2026.07** (the `wrynose-8.0` pin), not a `main` snapshot;
- `mmc list` → eMMC is `mmc 0`; `part list mmc 0` → `boot`, `rootfs_a`,
  `rootfs_b`, `data`;
- `printenv loadaddr fdt_addr_r ramdisk_addr_r fdtfile bootlimit altbootcmd`.

Then `boot` and expect, in order:
- `A/B: booting slot partition rootfs_a (mmc 0:2)` (RAUC also prints the
  `BOOT_ORDER` selection);
- `Kernel command line:` with `root=PARTLABEL=rootfs_a … rauc.slot=A` (RAUC) or
  `root=LABEL=otaroot_a` (SWUpdate);
- the device tree is `imx6dl-colibri-eval-v3.dtb`, or `imx6dl-colibri-v1.2-eval-v3.dtb`
  on a V1.2 module (`printenv variant fdt_board fdtfile`); Ethernet comes up;
- greenboot reports healthy; login prompt.

On the device (`torizon` user, then `enable-access.sh`):
- `fw_printenv BOOT_ORDER BOOT_A_LEFT BOOT_B_LEFT` (RAUC) or
  `fw_printenv rootfs_slot bootcount upgrade_available` (SWUpdate) — the env is
  read through `/etc/fw_env.config` (`/dev/emmc-boot0 -0x2200 0x2000`);
- `rauc status` shows A booted / good, B inactive (RAUC);
- `lsblk`: slots 1280 MiB each; `data` grown to fill the eMMC after first boot;
- `free -m` and `systemctl --failed` for a baseline on 512 MB.

## M2 — local A→B

Copy the payload to `/var` (data partition), then drive the real handler
contract, as on the Verdins (`docs/updates-and-rollback.md`):
- RAUC: `rauc install <bundle>.raucb`, reboot → boots `rootfs_b`, greenboot marks
  it good (`rauc status`: B booted, good).
- SWUpdate: run `swupdate_actions.sh` with `SECONDARY_FIRMWARE_PATH`, `_SHA256`
  and `SECONDARY_CUSTOM_METADATA='{}'`, reboot, then complete-install → `ok`.
Then B→A the same way. Watch memory during `rauc install` (squashfs mount) on
512 MB.

## M3 — rollback

Build the rollback-test image (`torizon-ab-rollback-test`, its greenboot check
always fails), install it as an update, reboot. Expect three failed boots, then
U-Boot `altbootcmd` → back on the previous slot, update reported failed /
"rolled back", the previous slot still good. Then install a good payload again
to leave the board on a healthy image.

## Results (2026-12-02)

Colibri iMX6DL 512 MB V1.0A (product 0015) on the Eval Board V3, flashed with
Option B. Every milestone passed on **both** backends, with no change to the
machine data.

| | RAUC | SWUpdate |
|---|---|---|
| M0 flash | ✅ ~9 min | ✅ ~6 min |
| M1 boot A | ✅ `root=PARTLABEL=rootfs_a … rauc.slot=A` | ✅ `root=LABEL=otaroot_a` |
| M2 A→B, B→A | ✅ handler `need-completion` → auto reboot → `ok` | ✅ same |
| M3 rollback | ✅ 3 failed boots on B → A, `failed` / "rolled back" | ✅ same, `rollback=1` |

- U-Boot 2026.07; `fdtfile` resolved to the eval-v3 DTB; eMMC user area 3.7 GiB;
  slots 1.3 GiB, data grown to ~1.1 GiB on first boot; `fw_printenv` reads the
  boot0 env.
- About 330 MB RAM free after boot (192 MB is reserved for CMA); `rauc install`
  of a 160 MB bundle had no memory trouble.
- **Bug found and fixed:** usermount mounted the inactive slot under `/media`, so
  a plain `rauc install` failed "Device or resource busy" (the handlers unmount
  first, so OTA was not affected). usermount is now patched to skip devices
  marked `UDISKS_IGNORE` (`rauc-decisions.md` D4).
- Known, not specific to this port: `systemd-networkd-wait-online` fails; "Failed
  unmounting /var" at shutdown; usermount logs an error for RAUC's bundle loop
  device.
- Bench note: `tests/hardware/serial-lib.sh` refuses a path ending in `ttyUSB5`
  (a guard for another bench); pass the adapter's `/dev/serial/by-id/` path.

## Done when

M0–M3 pass on both backends. Then `colibri-imx6` goes into the workflow's
`VALIDATED` list (the CI matrix entry comes with the merge).
