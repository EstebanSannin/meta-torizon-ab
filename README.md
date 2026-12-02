# meta-torizon-ab

A Torizon OS variant **without OSTree**, using a classic **A/B dual-rootfs**
scheme, with the OS update applied by **SWUpdate or RAUC** (selectable per
distro), while keeping the Torizon update/cloud stack: aktualizr (as a
download+verify-only *primary*), Remote Access Client (RAC), tzn-mqtt and
auto-provisioning.

Images: `torizon-minimal-ab` (no container engine) and `torizon-docker-ab`
(with Docker).

## Supported machines

| Machine | SoC / boot | Validated (both backends) |
|---------|------------|---------------------------|
| `genericx86-64` | x86-64, GRUB/EFI | QEMU: local + Torizon Cloud update, rollback |
| `verdin-am62p`  | TI AM62P, U-Boot | hardware: local + Torizon Cloud update, rollback |
| `verdin-imx8mp` | NXP i.MX8M Plus, U-Boot | hardware: local + Torizon Cloud update, rollback |
| `colibri-imx6`  | NXP i.MX6DL, U-Boot, 32-bit | hardware: local update, rollback |

`intel-corei7-64` uses the x86 path too. A new U-Boot board is mostly
per-machine data: see [docs/uboot-rauc-porting.md](./docs/uboot-rauc-porting.md).

## Updater backends: SWUpdate or RAUC

The same layer builds either backend, selected by the distro. Everything above
aktualizr's **generic-secondary** ("Subsystem Update") seam is shared; only the
action handler and the update payload differ.

| Distro | Backend | Payload | Slot identity | Boot selection / rollback (GRUB · U-Boot) |
|--------|---------|---------|---------------|---------------------------|
| `torizon-ab`      | SWUpdate | `.swu`            | ext4 FS label (`otaroot_a`/`otaroot_b`) | grubenv `bootcount`/`bootlimit` · U-Boot `bootcount`/`bootlimit`/`altbootcmd` |
| `torizon-ab-rauc` | RAUC     | `.raucb` (signed) | GPT PARTLABEL (`rootfs_a`/`rootfs_b`)    | RAUC GRUB backend (`ORDER`/`_OK`/`_TRY`) · RAUC U-Boot backend (`BOOT_ORDER`/`BOOT_x_LEFT`) |

Both confirm/roll back via greenboot health checks. The distro selection is the
only choice you make; the shared foundation lives in
`conf/distro/include/torizon-ab-common.inc`.

See [docs/rauc-decisions.md](./docs/rauc-decisions.md) for the RAUC architecture
and rationale (and the decisions behind this split), and
[docs/rauc-cloud-test.md](./docs/rauc-cloud-test.md) for the RAUC end-to-end
cloud runbook.

## Features

- **No OSTree.** Neither distro enables the `sota` feature, so `sota.bbclass`
  and the OSTree image pipeline are never pulled in; the update stack is re-added
  explicitly.
- **A/B rootfs.** Two rootfs slots, a shared boot partition (EFI on x86, a FAT
  partition with `boot.scr` on U-Boot boards), and a shared data partition.
  Kernel+initramfs live inside each slot, so a single write of the update payload
  (`.swu`/`.raucb`) updates kernel+userspace atomically per slot.
- **Torizon-native delivery.** The OS update rides aktualizr's **generic
  secondary** mechanism; the primary is verify-only (`[pacman] type = "none"`).
- **Rollback.** greenboot health checks plus the bootloader's boot counting
  (see the table above) roll back to the previous slot on a bad update.
- **Persistence.** Config (`/etc` overlay), `/home`, and `/var` persist across
  slots on the shared data partition — passwords, SSH host keys, `machine-id`,
  NetworkManager, user data all survive updates.

## Documentation

- [docs/architecture.md](./docs/architecture.md) — components, partition layout,
  layer map, the updater-backend axis, and why it isn't stock Torizon.
- [docs/updates-and-rollback.md](./docs/updates-and-rollback.md) — the end-to-end
  update flow (SWUpdate and RAUC), rollback mechanism, and how to test it.
- [docs/rauc-decisions.md](./docs/rauc-decisions.md) — RAUC architecture, the
  decisions taken, and rejected alternatives.
- [docs/rauc-cloud-test.md](./docs/rauc-cloud-test.md) — RAUC end-to-end cloud
  test runbook (provision → push `.raucb` → aktualizr + RAUC apply → verify).
- [docs/persistence.md](./docs/persistence.md) — `/etc` overlay + `/home` +
  `/var` design, first-boot seeding, and tradeoffs.
- [docs/roadmap.md](./docs/roadmap.md) — task backlog with acceptance criteria
  (delivered + planned work, priorities TBD).
- [docs/uboot-rauc-porting.md](./docs/uboot-rauc-porting.md) — how to add a
  U-Boot board, with the Verdin and Colibri examples.
- [docs/am62p-hardware-loop.md](./docs/am62p-hardware-loop.md) and
  [docs/colibri-imx6-hardware-test.md](./docs/colibri-imx6-hardware-test.md) —
  build, flash and test on real hardware.

## Prerequisites

The easy way is the `torizon-ab-manifest` repo: it adds this layer, meta-swupdate
and meta-rauc on top of the Torizon manifest, for the matching branch.

By hand: the updater layer is not in the Torizon manifest, so clone the one for
the backend you build (or both), on the Yocto release of this branch
(**wrynose** for `wrynose-8.x.y`, **scarthgap** for `scarthgap-7.x.y`):

```sh
cd layers
git clone -b wrynose https://github.com/sbabic/meta-swupdate.git   # SWUpdate backend
git clone -b wrynose https://github.com/rauc/meta-rauc.git         # RAUC backend
```

## Enable the layers

`meta-toradex-torizon` is added dynamically by `setup-environment`, so register
these **after** sourcing the environment (add only the updater layer for the
backend you build):

```sh
bitbake-layers add-layer ../layers/meta-swupdate   # for torizon-ab (SWUpdate)
bitbake-layers add-layer ../layers/meta-rauc       # for torizon-ab-rauc (RAUC)
bitbake-layers add-layer ../layers/meta-torizon-ab
```

## Build

Set `MACHINE` and the `DISTRO` for the backend you want (in `local.conf` or the
environment), then build the image and its update artifact. The update-artifact
target builds the OS image as a dependency, so it produces both the flashable
`.wic` and the update payload.

```sh
# --- SWUpdate backend --- (MACHINE=genericx86-64 DISTRO=torizon-ab)
bitbake torizon-minimal-ab      # A/B OS image (.wic)
bitbake torizon-ab-swu          # its .swu update artifact
bitbake torizon-docker-ab       # Docker image variant
bitbake torizon-docker-ab-swu

# --- RAUC backend --- (MACHINE=genericx86-64 DISTRO=torizon-ab-rauc)
bitbake torizon-minimal-ab      # A/B OS image (.wic)
bitbake torizon-ab-bundle       # its signed .raucb update artifact
```

## Deploy / update

1. Flash the `.wic` to the device (slot A populated, slot B empty), boot,
   provision to Torizon Cloud.
2. Upload the rootfs update payload — `.swu` for `torizon-ab`, `.raucb` for
   `torizon-ab-rauc` — to Torizon Cloud as a **custom "Other" package** for
   `ecu_hardware_id = "<machine>-rootfs"` (Web UI is the reliable path — see
   [updates-and-rollback](./docs/updates-and-rollback.md#cloud-delivery-note-both-backends)).
3. Create/launch the update targeting the `<machine>-rootfs` secondary.

## Status

Both backends work on every machine in the table above: flash, boot slot A,
A→B and B→A updates, rollback after failed boots, and `/etc` / `/home` / `/var`
persisted. Torizon Cloud updates are validated on the x86 and Verdin targets.

> **Known issue — RAUC reboot race (QEMU only).** The handler triggers the reboot
> from inside the install action. On a fast-rebooting QEMU target this can outrun
> aktualizr's pending-install record, so the cloud reports **failed** although
> the device booted the new slot. It did not reproduce on real hardware, where
> cloud updates report Completed. See [docs/rauc-decisions.md](./docs/rauc-decisions.md).

### Known follow-ups / tuning

- **Production image sizing.** The rootfs `.ext4` is ~1.5× content
  (`IMAGE_OVERHEAD_FACTOR`); slots must exceed it. Slot sizes are per machine
  (`TORIZON_AB_*_SIZE`, see [docs/architecture.md](./docs/architecture.md)), and
  the build fails if the rootfs does not fit. Shrink it (`IMAGE_OVERHEAD_FACTOR=1`
  / fixed `IMAGE_ROOTFS_SIZE`) to reduce slot and payload size.
- **Signing / keys.** RAUC bundles are always signed; the RAUC backend currently
  ships in-tree **development** keys — replace with production key management
  before shipping. For the SWUpdate backend, `.swu` signing is optional (the
  payload is already Uptane-verified by aktualizr) and not yet enabled.
- **Primary Uptane target** — the primary is inert (`type=none`); decide what,
  if anything, it should track for cloud reporting.
