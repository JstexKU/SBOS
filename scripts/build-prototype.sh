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
# Pin upstream Buildroot tag and commit; verify the signed tag.
git init -q "$work/buildroot-2025.02.1"
git -C "$work/buildroot-2025.02.1" fetch --depth=1 https://github.com/buildroot/buildroot.git refs/tags/2025.02.1:refs/tags/2025.02.1
test "$(git -C "$work/buildroot-2025.02.1" rev-parse refs/tags/2025.02.1)" = 9c620fff76afc66eab90ddc3870b9ba0504882ac
test "$(git -C "$work/buildroot-2025.02.1" rev-parse 'refs/tags/2025.02.1^{commit}')" = 3815d578c5759fa824322ea3d95ad51b55ab888e
brkey=18C7DF2819C1733D822D599EA500D6EE9CB0E540
gpg --batch --keyserver hkps://keyserver.ubuntu.com --recv-keys "$brkey"
git -C "$work/buildroot-2025.02.1" verify-tag --raw 2025.02.1 2> "$out/buildroot-signature.txt"
awk -v fp="$brkey" '$1=="[GNUPG:]" && $2=="VALIDSIG" && ($3==fp || $NF==fp) {ok=1} END {exit !ok}' "$out/buildroot-signature.txt"
git -C "$work/buildroot-2025.02.1" checkout --detach 3815d578c5759fa824322ea3d95ad51b55ab888e
tar -xf "$work/linux.tar.xz" -C "$work"
export ARCH=arm64 CROSS_COMPILE=aarch64-linux-gnu-
cd "$work/linux-7.4"
# Experimental minimal profile; retain the known buildable baseline in git history.
cat "$repo/kernel/sbos.fragment" "$repo/kernel/sbos-minimal.fragment" > "$work/required.config"
make KCONFIG_ALLCONFIG="$work/required.config" allnoconfig
cp .config "$out/kernel.config"
while IFS= read -r option; do
  grep -Fxq "$option" .config || { echo "Unresolved kernel requirement: $option"; exit 1; }
done < <(grep '^CONFIG_.*=y
make -j"$(nproc)" Image.gz rockchip/rk3566-orangepi-3b-v2.1.dtb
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
python3 - <<'PY'
from pathlib import Path
size = sum(p.stat().st_size for p in [Path("Image.gz"), Path("rootfs.cpio.xz"), *Path(".").glob("*.dtb")])
baseline = 18128944
print(f"Payload: {size} bytes; baseline: {baseline}; reduction: {(1-size/baseline)*100:.2f}%")
print(f"Remaining before bootloader and SPI layout: {16777216-size} bytes")
PY
sha256sum Image.gz rootfs.cpio.xz *.dtb *.config sizes.txt kernel-signature.txt kernel-source.sha256 buildroot-signature.txt > SHA256SUMS
echo "Prototype components only; no boot or SPI qualification"
 "$work/required.config")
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
sha256sum Image.gz rootfs.cpio.xz *.dtb *.config sizes.txt kernel-signature.txt kernel-source.sha256 buildroot-signature.txt > SHA256SUMS
echo "Prototype components only; no boot or SPI qualification"
