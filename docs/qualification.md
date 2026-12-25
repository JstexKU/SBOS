# Prototype qualification

1. Verify exact source revisions and authenticated inputs. Build rootfs and kernel independently; inspect resolved Kconfig for required built-in drivers and record image sizes.
2. Boot SD prototype without NVMe. Verify serial console, HDMI, USB keyboard and rootfs in RAM.
3. Attach storage and discover NVMe/SD/eMMC/USB read-only. Verify ext4/Btrfs/FAT.
4. Test kexec with exact target Image, initramfs, DTB and command line. Verify NVMe root, interrupt and device reinitialization. Test repeated boots; retain full-reset fallback.
5. Only after independent recovery and exact SPI map review, assemble and validate a full candidate under 16 MiB. No automatic flash.

All physical checks pending. Config fragments are hypotheses until resolved against selected kernel.
