/* SPDX-License-Identifier: MIT */
#define _GNU_SOURCE

#include "sbos.h"

#include <sched.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <unistd.h>

static int mount_device(const char *device,
                        struct sbos_registry *registry,
                        const char *config_path,
                        const char *label,
                        enum sbos_boot_mode mode)
{
    struct sbos_filesystem fs;
    struct stat st;
    const char *options = "";
    char directory[] = "/tmp/sbos-mount-XXXXXX";
    int result;

    if (stat(device, &st) || !S_ISBLK(st.st_mode)) {
        fprintf(stderr, "Not a block device\n");
        return -1;
    }

    if (sbos_probe_filesystem(device, &fs) ||
        strcmp(fs.usage, "filesystem")) {
        fprintf(stderr, "Unknown or ambiguous filesystem\n");
        return -1;
    }

    if (!strcmp(fs.type, "ext4"))
        options = "noload";
    else if (!strcmp(fs.type, "btrfs"))
        options = "rescue=nologreplay,subvolid=5";
    else if (strcmp(fs.type, "vfat")) {
        fprintf(stderr, "Unsupported filesystem\n");
        return -1;
    }

    if (unshare(CLONE_NEWNS)) {
        perror("Mount namespace");
        return -1;
    }

    if (mount(NULL, "/", NULL, MS_REC | MS_PRIVATE, NULL)) {
        perror("Private mount namespace");
        return -1;
    }

    if (!mkdtemp(directory)) {
        perror("Temporary directory");
        return -1;
    }

    printf("Device: %s\n", device);
    printf("Filesystem: %s\n", fs.type);
    printf("UUID: %s\n", fs.uuid);

    unsigned long flags = MS_RDONLY | MS_NODEV |
                          MS_NOSUID | MS_NOEXEC;

    if (mount(device, directory, fs.type, flags, options)) {
        perror("Read-only mount");
        rmdir(directory);
        return -1;
    }

    char marker[SBOS_MAX_PATH];

    int n = snprintf(marker, sizeof(marker),
                     "%s/SBOSBOOT.ID", directory);

    if (config_path && label) {
        int rootfd = open(directory,
                          O_RDONLY | O_DIRECTORY | O_CLOEXEC);

        if (rootfd < 0) {
            perror("Open mounted filesystem");
            result = -1;
        } else {
            result = sbos_prepare_boot(rootfd, config_path,
                                       label, mode);
            close(rootfd);
        }
    } else if (registry &&
        (!strcmp(fs.label, "SBOSBOOT") ||
         (n > 0 && (size_t)n < sizeof(marker) &&
          !lstat(marker, &st)))) {
        printf("Skipping SBOS boot partition: %s\n", device);
        result = 0;
    } else {
        result = sbos_collect(directory, device, &fs, registry);
    }

    bool cleanup_failed = false;

    if (umount(directory)) {
        perror("Unmount");
        cleanup_failed = true;
    } else if (rmdir(directory)) {
        perror("Remove temporary directory");
        cleanup_failed = true;
    }

    if (cleanup_failed) {
        if (!result && mode == SBOS_BOOT_EXECUTE) {
            if (sbos_kexec_unload())
                perror("WARNING: kexec unload");
        }

        return -1;
    }

    return result;
}


int sbos_discover_device(const char *device)
{
    return sbos_collect_device(device, NULL);
}


int sbos_collect_device(const char *device,
                        struct sbos_registry *registry)
{
    return mount_device(device, registry, NULL, NULL, SBOS_BOOT_DRY_RUN);
}

int sbos_preflight_device(const char *device,
                          const char *config_path,
                          const char *label)
{
    return mount_device(device, NULL, config_path, label, SBOS_BOOT_DRY_RUN);
}


int sbos_boot_device(const char *device,
                     const char *config_path,
                     const char *label,
                     enum sbos_boot_mode mode)
{
    return mount_device(device, NULL, config_path,
                        label, mode);
}
