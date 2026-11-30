# meta-toradex-bsp wrynose-8.0 ships the 88W8997 SDIO-UART combo firmware
# (mrvl/sdiouart8997_combo_v4.bin) in its own recipe, firmware-nxp-wifi-nxp8997-sdio,
# written for a meta-freescale that no longer has a subpackage of that name. The
# meta-freescale wrynose revision in the Torizon 8 manifest still has it, so both
# recipes produce the package firmware-nxp-wifi-nxp8997-sdio and the build stops
# ("trying to install files into a shared area"). Drop the old subpackage and the
# symlink it shipped; the BSP package of the same name replaces it (also for
# ${PN}-all-sdio). Drop this once meta-freescale drops the subpackage itself.
PACKAGES:remove = "${PN}-nxp8997-sdio"

do_install:append() {
    rm -f ${D}${nonarch_base_libdir}/firmware/mrvl/sdiouart8997_combo_v4.bin
}
