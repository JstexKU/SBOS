#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail

repo=$(cd "$(dirname "$0")/.." && pwd)
src="$repo/prototype"
sd="$repo/sd-prototype"
out="$repo/artifacts"

# Remove stale packaging output from previous builds.
rm -rf -- "$out"
mkdir -p "$out"

(cd "$src"; sha256sum -c SHA256SUMS)

for name in kernel rootfs boot-components sources; do
    mkdir -p "$out/sbos-$name"
done

kernel="$out/sbos-kernel"
rootfs="$out/sbos-rootfs"
boot="$out/sbos-boot-components"
sources="$out/sbos-sources"

cp "$src/Image.gz" "$src/"*.dtb "$src/kernel.config" "$kernel/"
cp "$src/kernel-signature.txt" "$src/kernel-source.sha256" "$kernel/"

cp "$src/rootfs.cpio.xz" "$src/buildroot.config" "$rootfs/"
cp "$src/buildroot-signature.txt" "$rootfs/"

cp "$kernel/"* "$rootfs/"* "$boot/"
cp "$src/sizes.txt" "$boot/"

mkdir -p "$sources/linux-buildroot"
cp -a "$src/sources/." "$sources/linux-buildroot/"
cp "$src/"*.config "$src/"*signature.txt "$src/kernel-source.sha256" "$sources/"

mkdir -p "$sources/sbos"
git -C "$repo" archive HEAD | tar -xf - -C "$sources/sbos"

if [[ "${SBOS_PACKAGE_SD:-0}" == 1 ]]; then
    test -s "$sd/sbos-orangepi-3b-sd.img"
    (cd "$sd"; sha256sum -c local-image.sha256)

    image="$out/sbos-sd-image"
    mkdir -p "$image"

    cp "$sd/sbos-orangepi-3b-sd.img" "$image/"
    cp "$sd/local-image.sha256" "$image/"
    cp "$sd/uboot.config" "$sd/uboot-layout.txt" "$image/"
    cp "$sd/source-revisions.txt" "$image/"
    cp -a "$sd/licenses" "$image/"

    mkdir -p "$sources/bootloader"
    cp -a "$sd/sources/." "$sources/bootloader/"
    cp -a "$sd/licenses" "$sources/bootloader/"
fi

for dir in "$out"/sbos-*; do
    git -C "$repo" rev-parse HEAD > "$dir/BUILD_COMMIT"
    (
        cd "$dir"
        find . -type f ! -path "./SHA256SUMS" -print0 |
            sort -z |
            xargs -0 sha256sum > SHA256SUMS
        sha256sum -c SHA256SUMS
    )
done

echo "=== SBOS artifact sizes ==="
du -sh "$out"/sbos-*
