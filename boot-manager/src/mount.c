/* SPDX-License-Identifier: MIT */
#define _GNU_SOURCE

#include "sbos.h"

#include <sched.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <unistd.h>

int sbos_discover_device(const char *device)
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

    result = sbos_discover(directory);

    if (umount(directory)) {
        perror("Unmount");
        return -1;
    }

    if (rmdir(directory)) {
        perror("Remove temporary directory");
        return -1;
    }

    return result;
}
