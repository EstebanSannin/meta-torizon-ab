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

**Option B — `uuu`, no Tezi.** In recovery, boot our own U-Boot over USB and write
through its fastboot (`CONFIG_FASTBOOT_UUU_SUPPORT`, VID:PID `1b67:4000`):
`SDP: boot -f u-boot-with-spl.imx` → `SDPV: write -f u-boot-with-spl.imx -skipspl`
→ `SDPV: jump` → `FB: ucmd mmc dev 0 0` → `FB: write` the wic to the user area →
`FB: ucmd mmc dev 0 1` → write `SPL` at block 2 and `u-boot.img` at block 138 →
`FB: ucmd mmc partconf 0 1 1 0` → `FB: done`. Check the SDP steps on the first
run; they are the i.MX6 counterpart of the proven i.MX8MP flow.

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

## Done when

M0–M3 pass on both backends. Then `colibri-imx6` goes into the workflow's
`VALIDATED` list (the CI matrix entry comes with the merge).
