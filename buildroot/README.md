# Buildroot prototype

Initial target is an AArch64 initramfs, not a flashable image. Buildroot 2025.02.1 is a historical prototype baseline, not a current security-qualified release. Verify upstream archive hash/signature and select a maintained version before release. Kernel baseline is Linux 7.3.8 from OpiArch evidence; do not assume kexec or HDMI works. Start with upstream rockchip-compatible arm64 defconfig and explicit built-in storage/console support. No SPI writes.
