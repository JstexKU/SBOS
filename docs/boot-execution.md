# Experimental boot execution

SBOS supports native ARM64 kexec_file_load preparation.

## Trust policy

Trusted profiles are stored in /etc/sbos/trusted.d/.
Each .profile file contains exactly four lowercase SHA256
digests, one per line:

1. Kernel Image
2. Initramfs
3. External DTB
4. Kernel command line, without a terminating NUL or newline

Profiles must be provisioned by a trusted administrator.
Discovered operating systems cannot enroll themselves.
The default trust store is empty.

## Hardware requirements

- Orange Pi 3B v2.1
- SBOS PCIe handoff ABI version 1
- irqchip.gicv3_nolpi=1
- Untainted running kernel
- Enabled kexec interface
- Empty kexec slot

## Experimental commands

    sbosctl boot --dry-run DEVICE CONFIG LABEL
    sbosctl boot --test-load --inherit-dtb DEVICE CONFIG LABEL

Test-load loads and unloads a kernel without executing it.
The external DTB is validated but not passed to kexec_file_load.
ARM64 inherits the running device tree.

The SBOS lock coordinates SBOS instances only.
Concurrent external kexec operations are unsupported.

## Limitations

This is not Secure Boot.
Hardware qualification is preliminary.
Actual kernel execution is not implemented in this revision.
SPI installation is outside the scope of this experiment.
