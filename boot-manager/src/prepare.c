#define _GNU_SOURCE
/* SPDX-License-Identifier: MIT */

#include "sbos.h"

#include <stdio.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <sys/stat.h>
#include <unistd.h>

#define SBOS_MAX_KERNEL_SIZE (256ULL * 1024 * 1024)
#define SBOS_MAX_INITRD_SIZE (512ULL * 1024 * 1024)
#define SBOS_MAX_DTB_SIZE (2ULL * 1024 * 1024)

static bool check_size(int fd, uint64_t limit)
{
    struct stat st;

    return !fstat(fd, &st) &&
           S_ISREG(st.st_mode) &&
           st.st_size > 0 &&
           (uint64_t)st.st_size <= limit;
}

static int open_snapshot(int rootfd,
                         const char *path,
                         uint64_t limit)
{
    int source = sbos_open_file(rootfd, path);

    if (source < 0)
        return -1;

    int snapshot = sbos_snapshot_file(source, limit);

    close(source);

    return snapshot;
}

void sbos_boot_files_close(struct sbos_boot_files *files)
{
    if (files->kernel_fd >= 0)
        close(files->kernel_fd);

    if (files->initrd_fd >= 0)
        close(files->initrd_fd);

    if (files->dtb_fd >= 0)
        close(files->dtb_fd);

    files->kernel_fd = -1;
    files->initrd_fd = -1;
    files->dtb_fd = -1;
}

int sbos_boot_files_open(int rootfd,
                         const struct sbos_entry *entry,
                         struct sbos_boot_files *files)
{
    files->kernel_fd = -1;
    files->initrd_fd = -1;
    files->dtb_fd = -1;

    if (!entry->supported ||
        !entry->kernel[0] ||
        !entry->initrd[0] ||
        !entry->dtb[0]) {
        fprintf(stderr, "Incomplete or unsupported boot entry\n");
        goto fail;
    }

    files->kernel_fd =
        open_snapshot(rootfd, entry->kernel, SBOS_MAX_KERNEL_SIZE);

    if (files->kernel_fd < 0 ||
        !check_size(files->kernel_fd, SBOS_MAX_KERNEL_SIZE) ||
        !sbos_check_arm64_image(files->kernel_fd)) {
        fprintf(stderr, "Invalid ARM64 kernel Image\n");
        goto fail;
    }

    files->initrd_fd =
        open_snapshot(rootfd, entry->initrd, SBOS_MAX_INITRD_SIZE);

    if (files->initrd_fd < 0 ||
        !check_size(files->initrd_fd, SBOS_MAX_INITRD_SIZE)) {
        fprintf(stderr, "Invalid initramfs file\n");
        goto fail;
    }

    files->dtb_fd =
        open_snapshot(rootfd, entry->dtb, SBOS_MAX_DTB_SIZE);

    if (files->dtb_fd < 0 ||
        !sbos_dtb_compatible(
            files->dtb_fd,
            "xunlong,orangepi-3b-v2.1")) {
        fprintf(stderr, "Invalid or incompatible DTB\n");
        goto fail;
    }

    return 0;

fail:
    sbos_boot_files_close(files);
    return -1;
}


int sbos_prepare_boot(int rootfd,
                      const char *config_path,
                      const char *label,
                      enum sbos_boot_mode mode)
{
    struct sbos_config *config = calloc(1, sizeof(*config));

    if (!config)
        return -1;

    int result = -1;
    int fd = sbos_open_file(rootfd, config_path);

    if (fd < 0) {
        fprintf(stderr, "Cannot open boot configuration\n");
        goto cleanup;
    }

    char fdpath[64];

    snprintf(fdpath, sizeof(fdpath),
             "/proc/self/fd/%d", fd);

    int parsed = sbos_parse_extlinux(fdpath, config);

    close(fd);

    if (parsed) {
        fprintf(stderr, "Invalid boot configuration\n");
        goto cleanup;
    }

    const struct sbos_entry *entry = NULL;

    for (size_t i = 0; i < config->count; ++i) {
        if (!strcmp(config->entries[i].label, label)) {
            entry = &config->entries[i];
            break;
        }
    }

    if (!entry) {
        fprintf(stderr, "Boot entry not found\n");
        goto cleanup;
    }

    struct sbos_boot_files files;

    if (sbos_boot_files_open(rootfd, entry, &files))
        goto cleanup;

    struct sbos_digests actual = {0};

    if (sbos_sha256_fd(files.kernel_fd, actual.kernel) ||
        sbos_sha256_fd(files.initrd_fd, actual.initrd) ||
        sbos_sha256_fd(files.dtb_fd, actual.dtb) ||
        sbos_digest_cmdline(entry->cmdline, actual.cmdline)) {
        fprintf(stderr, "SHA256 calculation failed\n");
        sbos_boot_files_close(&files);
        goto cleanup;
    }

    printf("\nSBOS Boot Preflight\n\n");
    printf("ARM64 Image:          PASS\n");
    printf("Initramfs size:       PASS\n");
    printf("DTB structure:        PASS\n");
    printf("Board compatibility:  PASS\n");
    printf("File descriptors:     PASS\n");
    printf("Immutable snapshots:  PASS\n");
    printf("SHA256 calculation:   PASS\n");

    printf("\nComponent digests\n");
    printf("Kernel:  %s\n", actual.kernel);
    printf("Initrd:  %s\n", actual.initrd);
    printf("DTB:     %s\n\n", actual.dtb);

    printf("Cmdline: %s\n\n", actual.cmdline);

    int trustfd = open("/etc/sbos/trusted.d",
                       O_RDONLY | O_DIRECTORY |
                       O_CLOEXEC | O_NOFOLLOW);

    bool trusted = false;

    if (trustfd >= 0) {
        trusted = sbos_profile_match(trustfd, &actual);
        close(trustfd);
    }

    printf("Trusted digest verification: %s\n",
           trusted ? "PASS" : "NOT QUALIFIED");
    printf("\nHardware checks\n");

    bool qualified = sbos_hardware_qualified();

    printf("Hardware qualification: %s\n",
           qualified ? "PASS" : "NOT QUALIFIED");
    if (mode != SBOS_BOOT_DRY_RUN) {
        if (!trusted || !qualified) {
            fprintf(stderr,
                    "Test load blocked: qualification failed\n");
            result = -1;
        } else {
            puts("DTB policy: inherit current ARM64 DTB");
            if (mode == SBOS_BOOT_TEST_LOAD) {
                result = sbos_kexec_test_load(
                    &files, entry->cmdline);
            } else if (mode == SBOS_BOOT_EXECUTE) {
                if (!sbos_hardware_qualified()) {
                    result = -1;
                } else {
                    result = sbos_kexec_load(
                        &files, entry->cmdline);

                    if (result)
                        perror("kexec_file_load");
                    else
                        puts("Native kexec_file_load: PASS");
                }
            }
        }
    } else {
        puts("Execution: BLOCKED");
        puts("No kernel loaded or executed");
        result = 0;
    }

    sbos_boot_files_close(&files);

cleanup:
    free(config);
    return result;
}


int sbos_preflight(int rootfd,
                   const char *config_path,
                   const char *label)
{
    return sbos_prepare_boot(rootfd, config_path,
                             label, SBOS_BOOT_DRY_RUN);
}
