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

# Apply SBOS patches to authenticated upstream kernel sources.
shopt -s nullglob
patches=("$repo"/kernel/patches/*.patch)
for kernel_patch in "${patches[@]}"; do
  echo "Applying SBOS kernel patch: $(basename "$kernel_patch")"
  patch --batch --forward --fuzz=0 -p1 < "$kernel_patch"
done
shopt -u nullglob

# Experimental minimal profile; retain the known buildable baseline in git history.
cat "$repo/kernel/sbos.fragment" "$repo/kernel/sbos-minimal.fragment" > "$work/required.config"
printf '\nCONFIG_SUSPEND=y\n' >> "$work/required.config"
make KCONFIG_ALLCONFIG="$work/required.config" allnoconfig
cp .config "$out/kernel.config"
missing=0
while IFS= read -r option; do
  grep -Fxq "$option" .config || { echo "Unresolved kernel requirement: $option"; missing=1; }
done < <(grep -E '^(CONFIG_[A-Za-z0-9_]+=.*|# CONFIG_[A-Za-z0-9_]+ is not set)$' "$work/required.config")
test "$missing" -eq 0
make -j"$(nproc)" Image.gz rockchip/rk3566-orangepi-3b-v2.1.dtb
cp arch/arm64/boot/Image.gz "$out/"
cp arch/arm64/boot/dts/rockchip/rk3566-orangepi-3b-v2.1.dtb "$out/"
unset ARCH CROSS_COMPILE
cd "$work/buildroot-2025.02.1"
cp "$repo/buildroot/sbos_defconfig" "$work/sbos_defconfig"
printf '
BR2_ROOTFS_OVERLAY="%s"
' "$repo/buildroot/overlay" >> "$work/sbos_defconfig"
make BR2_EXTERNAL="$repo/buildroot/external" BR2_DEFCONFIG="$work/sbos_defconfig" defconfig
make -j"$(nproc)"
# Validate required SBOS userspace components.
test -x output/target/sbos-init
test -x output/target/usr/bin/modetest
test -x output/target/usr/bin/evtest
test -x output/target/sbin/init
test -x output/target/usr/bin/dtc
test -x output/target/usr/bin/fdtget
test -x output/target/usr/bin/fdtput
test -x output/target/usr/bin/fdtdump

test -x output/target/usr/bin/sha256sum
test -x output/target/usr/bin/sbosctl
test -x output/target/usr/bin/sbos-ui
file output/target/usr/bin/sbos-ui
readelf -h output/target/usr/bin/sbos-ui | grep -q AArch64
grep -qx "BR2_PACKAGE_SBOS_UI=y" .config
grep -qx "BR2_PACKAGE_SBOS_LVGL=y" .config
file output/target/usr/bin/sbosctl
readelf -h output/target/usr/bin/sbosctl | grep -q AArch64
grep -qx "BR2_PACKAGE_SBOS_MANAGER=y" .config
grep -qx "BR2_PACKAGE_UTIL_LINUX_LIBBLKID=y" .config
cp output/images/rootfs.cpio.xz "$out/"
cp .config "$out/buildroot.config"
mkdir -p "$out/sources"

# Preserve native SBOS Boot Manager sources.
tar --exclude=boot-manager/build --exclude=boot-ui/build \
    --exclude=__pycache__ \
    -C "$repo" -czf "$out/sources/sbos-manager.tar.gz" \
    boot-manager boot-ui buildroot/external buildroot/sbos_defconfig


# Preserve SBOS kernel patches and configuration fragments.
mkdir -p "$out/sources/sbos-kernel"
cp -a "$repo/kernel/." "$out/sources/sbos-kernel/"
(
  cd "$out/sources/sbos-kernel"
  find . -type f ! -name SHA256SUMS -print0 |
    sort -z |
    xargs -0 sha256sum > SHA256SUMS
)
cp "$work/linux.tar.xz" "$out/sources/linux-7.4.tar.xz"
cp "$work/linux.tar.sign" "$out/sources/linux-7.4.tar.sign"
make legal-info
cp -a output/legal-info "$out/sources/buildroot-legal-info"
git archive --format=tar --prefix=buildroot/ HEAD | gzip -n > "$out/sources/buildroot.tar.gz"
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
