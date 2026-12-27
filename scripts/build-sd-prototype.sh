#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
repo=$(cd "$(dirname "$0")/.." && pwd)
payload="$repo/prototype"
out="$repo/sd-prototype"
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
mkdir -p "$out"
(cd "$payload"; sha256sum -c SHA256SUMS)
uboot=127a42c7257a6ffbbd1575ed1cbaa8f5408a44b3
rkbin=98f106532c684c1741c10d027566bfd3662a4698
fetch_revision() {
    git init -q "$2"
    git -C "$2" fetch --depth=1 "$1" "$3"
    git -C "$2" checkout --detach FETCH_HEAD
    test "$(git -C "$2" rev-parse HEAD)" = "$3"
}
fetch_revision https://github.com/u-boot/u-boot.git "$work/uboot" "$uboot"
fetch_revision https://github.com/armbian/rkbin.git "$work/rkbin" "$rkbin"
ddr=rk35/rk3566_ddr_1056MHz_v1.21.bin
bl31=rk35/rk3568_bl31_v1.44.elf
test "$(git -C "$work/rkbin" hash-object "$ddr")" = 0c5ae55592c64c04df4742e5815171a023c94d7e
test "$(git -C "$work/rkbin" hash-object "$bl31")" = b1cc01b881582d9fde65aaee675cad10821661a8
export ROCKCHIP_TPL="$work/rkbin/$ddr" BL31="$work/rkbin/$bl31"
export CROSS_COMPILE=aarch64-linux-gnu-
export SOURCE_DATE_EPOCH=$(git -C "$work/uboot" show -s --format=%ct HEAD)
make -C "$work/uboot" orangepi-3b-rk3566_defconfig
make -C "$work/uboot" -j"$(nproc)"
boot="$work/uboot/u-boot-rockchip.bin"
test -s "$boot"
# Rockchip SD bootloader starts at sector 64; first partition starts at 16 MiB.
test "$(stat -c %s "$boot")" -le $((16*1024*1024-64*512))
mkdir -p "$work/fat/extlinux"
cp "$payload/rootfs.cpio.xz" "$payload/rk3566-orangepi-3b-v2.1.dtb" "$work/fat/"
gzip -dc "$payload/Image.gz" > "$work/fat/Image"
cat > "$work/fat/extlinux/extlinux.conf" <<'CONF'
DEFAULT sbos
TIMEOUT 50
MENU TITLE SBOS Development Boot Menu

LABEL sbos
    MENU LABEL SBOS - Normal boot
    LINUX /Image
    INITRD /rootfs.cpio.xz
    FDT /rk3566-orangepi-3b-v2.1.dtb
    APPEND earlycon=uart8250,mmio32,0xfe660000 console=tty1 console=ttyS2,1500000n8 loglevel=8 irqchip.gicv3_nolpi=1 rdinit=/sbos-init

LABEL sbos-1080p
    MENU LABEL SBOS - HDMI 1080p
    LINUX /Image
    INITRD /rootfs.cpio.xz
    FDT /rk3566-orangepi-3b-v2.1.dtb
    APPEND earlycon=uart8250,mmio32,0xfe660000 console=tty1 console=ttyS2,1500000n8 loglevel=8 irqchip.gicv3_nolpi=1 rdinit=/sbos-init video=HDMI-A-1:1920x1080@60D

LABEL sbos-720p
    MENU LABEL SBOS - HDMI 720p
    LINUX /Image
    INITRD /rootfs.cpio.xz
    FDT /rk3566-orangepi-3b-v2.1.dtb
    APPEND earlycon=uart8250,mmio32,0xfe660000 console=tty1 console=ttyS2,1500000n8 loglevel=8 irqchip.gicv3_nolpi=1 rdinit=/sbos-init video=HDMI-A-1:1280x720@60D

LABEL sbos-debug
    MENU LABEL SBOS - UART debug
    LINUX /Image
    INITRD /rootfs.cpio.xz
    FDT /rk3566-orangepi-3b-v2.1.dtb
    APPEND earlycon=uart8250,mmio32,0xfe660000 console=tty1 console=ttyS2,1500000n8 loglevel=8 irqchip.gicv3_nolpi=1 rdinit=/sbos-init ignore_loglevel

LABEL sbos-shell
    MENU LABEL SBOS - Emergency shell
    LINUX /Image
    INITRD /rootfs.cpio.xz
    FDT /rk3566-orangepi-3b-v2.1.dtb
    APPEND earlycon=uart8250,mmio32,0xfe660000 console=tty1 console=ttyS2,1500000n8 loglevel=8 irqchip.gicv3_nolpi=1 rdinit=/bin/sh ignore_loglevel
CONF
truncate -s 48M "$work/boot.fat"
mkfs.vfat -n SBOSBOOT "$work/boot.fat"
mcopy -s -i "$work/boot.fat" "$work/fat/"* ::
mdir -i "$work/boot.fat" ::/extlinux
img="$work/sbos-orangepi-3b-sd.img"
truncate -s 64M "$img"
printf 'label: dos\nunit: sectors\n\nstart=32768, size=98304, type=c, bootable\n' | sfdisk "$img"
dd if="$boot" of="$img" bs=512 seek=64 conv=notrunc status=none
dd if="$work/boot.fat" of="$img" bs=512 seek=32768 conv=notrunc status=none
cmp -n "$(stat -c %s "$boot")" "$boot" <(dd if="$img" bs=512 skip=64 status=none)
sfdisk --verify "$img"
cp "$work/uboot/.config" "$out/uboot.config"
cp "$work/uboot/simple-bin.map" "$out/uboot-layout.txt"
printf '%s\n' "$uboot" "$rkbin" > "$out/source-revisions.txt"
sha256sum "$img" | sed 's@  .*@  sbos-orangepi-3b-sd.img@' > "$out/local-image.sha256"
# Owner-approved board-specific combined image; never distribute standalone blobs.
mkdir -p "$out/licenses" "$out/sources"
cp "$work/rkbin/LICENSE.TXT" "$out/licenses/Rockchip-LICENSE.TXT"
cp "$work/uboot/Licenses/README" "$out/licenses/U-Boot-README"
cp "$work/uboot/Licenses/gpl-2.0.txt" "$out/licenses/U-Boot-GPL-2.0.txt"
git -C "$work/uboot" archive --format=tar --prefix=u-boot/ HEAD | gzip -n > "$out/sources/u-boot.tar.gz"
printf "%s\n" "https://github.com/armbian/rkbin/tree/$rkbin" "$ddr 0c5ae55592c64c04df4742e5815171a023c94d7e" "$bl31 b1cc01b881582d9fde65aaee675cad10821661a8" > "$out/sources/rockchip-inputs.txt"
if [[ "${SBOS_LOCAL_IMAGE:-0}" == 1 ]]; then
    cp "$img" "$out/"
fi
echo "SD image assembled and partition layout checked; physical boot not tested."
