/* SPDX-License-Identifier: MIT */
#ifndef SBOS_H
#define SBOS_H

#include <stdbool.h>
#include <stdint.h>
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

#define SBOS_MAX_REGISTRY_ENTRIES 256

struct sbos_boot_record {
    char device[SBOS_MAX_PATH];
    char config_path[SBOS_MAX_PATH];
    struct sbos_filesystem fs;
    struct sbos_entry entry;
    bool files_present;
    bool bootable;
};

struct sbos_registry {
    struct sbos_boot_record *records;
    size_t count;
    size_t capacity;
};

void sbos_registry_free(struct sbos_registry *registry);

int sbos_registry_add(struct sbos_registry *registry,
                      const char *device,
                      const char *config_path,
                      const struct sbos_filesystem *fs,
                      const struct sbos_entry *entry,
                      bool files_present);

void sbos_registry_print(const struct sbos_registry *registry);

int sbos_collect(const char *root,
                 const char *device,
                 const struct sbos_filesystem *fs,
                 struct sbos_registry *registry);

int sbos_collect_device(const char *device,
                        struct sbos_registry *registry);


int sbos_collect_all(struct sbos_registry *registry);

int sbos_inspect(const struct sbos_registry *registry,
                 const char *config_path,
                 const char *label,
                 bool dry_run);

bool sbos_check_arm64_image(int fd);

bool sbos_check_dtb(int fd);

bool sbos_dtb_compatible(int fd, const char *compatible);

struct sbos_boot_files {
    int kernel_fd;
    int initrd_fd;
    int dtb_fd;
};

void sbos_boot_files_close(struct sbos_boot_files *files);

int sbos_boot_files_open(int rootfd,
                         const struct sbos_entry *entry,
                         struct sbos_boot_files *files);

int sbos_preflight(int rootfd,
                   const char *config_path,
                   const char *label);

int sbos_preflight_device(const char *device,
                          const char *config_path,
                          const char *label);

int sbos_snapshot_file(int source, uint64_t limit);

int sbos_sha256_fd(int fd, char digest[65]);

struct sbos_digests {
    char kernel[65];
    char initrd[65];
    char dtb[65];
    char cmdline[65];
};

bool sbos_digests_match(const struct sbos_digests *actual,
                        const struct sbos_digests *trusted);

int sbos_digest_cmdline(const char *cmdline, char digest[65]);

bool sbos_profile_match(int rootfd,
                        const struct sbos_digests *actual);

int sbos_kexec_load(const struct sbos_boot_files *files,
                    const char *cmdline);

int sbos_kexec_unload(void);

bool sbos_hardware_qualified(void);

int sbos_kexec_test_load(const struct sbos_boot_files *files,
                         const char *cmdline);

enum sbos_boot_mode {
    SBOS_BOOT_DRY_RUN,
    SBOS_BOOT_TEST_LOAD,
    SBOS_BOOT_EXECUTE
};

int sbos_kexec_execute(void);

int sbos_prepare_boot(int rootfd,
                      const char *config_path,
                      const char *label,
                      enum sbos_boot_mode mode);

int sbos_boot_device(const char *device,
                          const char *config_path,
                          const char *label,
                     enum sbos_boot_mode mode);

#endif
