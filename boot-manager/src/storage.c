/* SPDX-License-Identifier: MIT */
#define _POSIX_C_SOURCE 200809L

#include "sbos.h"

#include <dirent.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/sysmacros.h>

static int read_attribute(const char *device,
                          const char *attribute,
                          char *value, size_t size)
{
    char path[SBOS_MAX_PATH];
    FILE *file;

    int n = snprintf(path, sizeof(path),
                     "/sys/class/block/%s/%s",
                     device, attribute);

    if (n < 0 || (size_t)n >= sizeof(path))
        return -1;

    file = fopen(path, "r");
    if (!file)
        return -1;

    if (!fgets(value, size, file)) {
        fclose(file);
        return -1;
    }

    fclose(file);
    value[strcspn(value, "\r\n")] = 0;

    return 0;
}

static const char *device_type(const char *name)
{
    if (!strncmp(name, "nvme", 4))
        return "NVMe";

    if (!strncmp(name, "mmcblk", 6)) {
        if (strstr(name, "boot") || strstr(name, "rpmb"))
            return NULL;

        return "SD/eMMC";
    }

    if (!strncmp(name, "sd", 2))
        return "SCSI";

    return NULL;
}

int sbos_scan_storage(void)
{
    struct dirent **devices = NULL;
    int count;
    unsigned int disks = 0;
    unsigned int partitions = 0;

    count = scandir("/sys/class/block", &devices,
                    NULL, alphasort);

    if (count < 0) {
        perror("Storage discovery");
        return -1;
    }

    printf("SBOS Storage Discovery\n\n");

    printf("%-20s %-12s %-12s %12s %-12s\n",
           "DEVICE", "TRANSPORT", "TYPE", "SIZE MiB", "FS");

    for (int i = 0; i < count; ++i) {
        const char *name = devices[i]->d_name;
        const char *type = device_type(name);
        char value[128];
        uint64_t sectors;
        bool partition;
        char device[SBOS_MAX_PATH];
        struct sbos_filesystem fs;

        if (!type)
            goto next;

        if (read_attribute(name, "size",
                           value, sizeof(value)))
            goto next;

        sectors = strtoull(value, NULL, 10);

        if (!sectors)
            goto next;

        partition = !read_attribute(name, "partition",
                                    value, sizeof(value));

        int n = snprintf(device, sizeof(device),
                         "/dev/%s", name);

        if (n < 0 || (size_t)n >= sizeof(device))
            goto next;

        int probe = sbos_probe_filesystem(device, &fs);

        printf("/dev/%-15s %-12s %-12s %12" PRIu64 " %-12s\n",
               name, type,
               partition ? "partition" : "disk",
               sectors / 2048,
               probe == 0 && fs.type[0] ? fs.type :
               probe == 1 || probe == 0 ? "-" : "unavailable");

        if (partition)
            ++partitions;
        else
            ++disks;

next:
        free(devices[i]);
    }

    free(devices);

    printf("\nDisks: %u\n", disks);
    printf("Partitions: %u\n", partitions);

    return 0;
}

static bool device_in_use(const char *device)
{
    struct stat st;

    if (stat(device, &st) || !S_ISBLK(st.st_mode))
        return true;

    FILE *file = fopen("/proc/self/mountinfo", "r");

    if (!file)
        return true;

    char *line = NULL;
    size_t capacity = 0;
    bool used = false;

    while (getline(&line, &capacity, file) >= 0) {
        unsigned int maj, min;

        if (sscanf(line, "%*u %*u %u:%u", &maj, &min) != 2) {
            used = true;
            break;
        }

        if (maj == major(st.st_rdev) &&
            min == minor(st.st_rdev)) {
            used = true;
            break;
        }
    }

    if (ferror(file))
        used = true;

    free(line);
    fclose(file);

    return used;
}

int sbos_collect_all(struct sbos_registry *registry)
{
    struct dirent **devices = NULL;
    int count;
    unsigned int scanned = 0;
    unsigned int skipped = 0;
    unsigned int failed = 0;

    count = scandir("/sys/class/block", &devices,
                    NULL, alphasort);

    if (count < 0) {
        perror("Storage discovery");
        return -1;
    }

    printf("SBOS Automatic OS Discovery\n\n");

    for (int i = 0; i < count; ++i) {
        const char *name = devices[i]->d_name;
        char value[128];
        char device[SBOS_MAX_PATH];
        struct sbos_filesystem fs;

        if (!device_type(name))
            goto next;

        if (read_attribute(name, "partition",
                           value, sizeof(value)))
            goto next;

        int n = snprintf(device, sizeof(device),
                         "/dev/%s", name);

        if (n < 0 || (size_t)n >= sizeof(device))
            goto next;

        if (sbos_probe_filesystem(device, &fs))
            goto next;

        if (strcmp(fs.usage, "filesystem"))
            goto next;

        if (strcmp(fs.type, "vfat") &&
            strcmp(fs.type, "ext4") &&
            strcmp(fs.type, "btrfs"))
            goto next;

        printf("Candidate: %s (%s)\n", device, fs.type);
        ++scanned;

        if (!registry)
            goto next;

        if (!strcmp(fs.label, "SBOSBOOT")) {
            printf("Skipping SBOS partition: %s\n", device);
            ++skipped;
            goto next;
        }

        if (!strcmp(fs.type, "btrfs")) {
            printf("Skipping Btrfs in automatic mode: %s\n",
                   device);
            ++skipped;
            goto next;
        }

        if (device_in_use(device)) {
            printf("Skipping mounted or unavailable device: %s\n",
                   device);
            ++skipped;
            goto next;
        }

        if (sbos_collect_device(device, registry))
            ++failed;


next:
        free(devices[i]);
    }

    free(devices);

    printf("\nCandidate partitions: %u\n", scanned);
    printf("Failed: %u\n", failed);

    if (registry)
        printf("Skipped: %u\n", skipped);

    return failed ? -1 : 0;
}

int sbos_discover_all(void)
{
    return sbos_collect_all(NULL);
}
