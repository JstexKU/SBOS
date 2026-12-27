/* SPDX-License-Identifier: MIT */
#ifndef SBOS_H
#define SBOS_H

#include <stdbool.h>
#include <stddef.h>

#define SBOS_MAX_ENTRIES 64
#define SBOS_MAX_LABEL 128
#define SBOS_MAX_TITLE 256
#define SBOS_MAX_PATH 4096
#define SBOS_MAX_CMDLINE 4096

struct sbos_entry {
    char label[SBOS_MAX_LABEL];
    char title[SBOS_MAX_TITLE];
    char kernel[SBOS_MAX_PATH];
    char initrd[SBOS_MAX_PATH];
    char dtb[SBOS_MAX_PATH];
    char cmdline[SBOS_MAX_CMDLINE];
    bool is_default;
    bool supported;
};

struct sbos_config {
    char title[SBOS_MAX_TITLE];
    char default_label[SBOS_MAX_LABEL];
    unsigned int timeout;
    size_t count;
    struct sbos_entry entries[SBOS_MAX_ENTRIES];
};

int sbos_parse_extlinux(const char *path,
                       struct sbos_config *config);

int sbos_scan_storage(void);

int sbos_discover(const char *root);

struct sbos_filesystem {
    char type[64];
    char uuid[128];
    char label[256];
    char usage[64];
    char partuuid[128];
};

int sbos_probe_filesystem(const char *device,
                          struct sbos_filesystem *fs);

int sbos_open_file(int rootfd, const char *path);

bool sbos_validate_file(int rootfd, const char *path);

bool sbos_validate_entry(int rootfd,
                         const struct sbos_entry *entry);

int sbos_discover_device(const char *device);

int sbos_discover_all(void);

#endif
