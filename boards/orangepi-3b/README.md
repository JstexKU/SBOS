# Orange Pi 3B v2.1

RK3566, AArch64 Cortex-A55. OpiArch reports two matching full 16 MiB SPI reads and successful independent RAM recovery. This is inherited evidence, not SBOS qualification.

Reference: https://github.com/JstexKU/OpiArch/blob/main/bootloader/README.md

U-Boot candidate: v2026.01, commit 127a42c7257a6ffbbd1575ed1cbaa8f5408a44b3, orangepi-3b-rk3566_defconfig. rkbin commit 98f106532c684c1741c10d027566bfd3662a4698; DDR rk3566_ddr_1056MHz_v1.21.bin; BL31 rk3568_bl31_v1.44.elf. Candidate is not identical to installed Armbian firmware. Vendor blob redistribution restrictions apply. Source: https://github.com/JstexKU/OpiArch/blob/main/scripts/build-uboot.sh

DTB: rk3566-orangepi-3b-v2.1.dtb. Linux 7.4 selected without additional PCIe patches; Buildroot 2025.02.1 prototype baseline pending archive verification. SPI offsets and usable payload budget not yet established. HDMI, USB, storage and kexec must be tested physically.
