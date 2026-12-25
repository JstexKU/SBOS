#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
repo=$(cd "$(dirname "$0")/.." && pwd)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
out="$repo/prototype"
mkdir -p "$out"
# Authenticate upstream Linux 7.4 using the release signing key qualified in OpiArch CI.
export GNUPGHOME="$work/gnupg"
mkdir -m 700 "$GNUPGHOME"
key=647F28654894E3BD457199BE38DBBDC86092693E
gpg --batch --keyserver hkps://keyserver.ubuntu.com --recv-keys "$key"
curl -fsSL --retry 3 --proto '=https' --proto-redir '=https' https://cdn.kernel.org/pub/linux/kernel/v7.x/linux-7.4.tar.xz -o "$work/linux.tar.xz"
curl -fsSL --retry 3 --proto '=https' --proto-redir '=https' https://cdn.kernel.org/pub/linux/kernel/v7.x/linux-7.4.tar.sign -o "$work/linux.tar.sign"
xz -dc "$work/linux.tar.xz" | gpg --batch --status-fd 1 --verify "$work/linux.tar.sign" - > "$out/kernel-signature.txt"
awk -v fp="$key" '$1=="[GNUPG:]" && $2=="VALIDSIG" && ($3==fp || $NF==fp) {ok=1} END {exit !ok}' "$out/kernel-signature.txt"
sha256sum "$work/linux.tar.xz" | sed 's@  .*@  linux-7.4.tar.xz@' > "$out/kernel-source.sha256"
# Buildroot archive hash is supplied explicitly by the caller after upstream verification.
: "${BUILDROOT_SHA256:?Verified Buildroot archive SHA256 required}"
[[ "$BUILDROOT_SHA256" =~ ^[0-9a-f]{64}$ ]]
curl --fail --location --proto '=https' https://buildroot.org/downloads/buildroot-2025.02.1.tar.xz -o "$work/buildroot.tar.xz"
echo "$BUILDROOT_SHA256  $work/buildroot.tar.xz" | sha256sum -c -
tar -xf "$work/linux.tar.xz" -C "$work"
tar -xf "$work/buildroot.tar.xz" -C "$work"
export ARCH=arm64 CROSS_COMPILE=aarch64-linux-gnu-
cd "$work/linux-7.4"
make defconfig
scripts/kconfig/merge_config.sh -m .config "$repo/kernel/sbos.fragment"
make olddefconfig
while IFS= read -r option; do
  grep -Fxq "$option" .config || { echo "Unresolved kernel requirement: $option"; exit 1; }
done < <(grep '^CONFIG_.*=y$' "$repo/kernel/sbos.fragment")
make -j"$(nproc)" Image.gz dtbs
cp arch/arm64/boot/Image.gz "$out/"
cp arch/arm64/boot/dts/rockchip/rk3566-orangepi-3b-v2.1.dtb "$out/"
cp .config "$out/kernel.config"
unset ARCH CROSS_COMPILE
cd "$work/buildroot-2025.02.1"
make BR2_DEFCONFIG="$repo/buildroot/sbos_defconfig" defconfig
make -j"$(nproc)"
cp output/images/rootfs.cpio.xz "$out/"
cp .config "$out/buildroot.config"
cd "$out"
wc -c Image.gz rootfs.cpio.xz *.dtb | tee sizes.txt
sha256sum Image.gz rootfs.cpio.xz *.dtb *.config sizes.txt kernel-signature.txt kernel-source.sha256 > SHA256SUMS
echo "Prototype components only; no boot or SPI qualification"
