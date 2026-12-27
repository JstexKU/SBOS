/* SPDX-License-Identifier: MIT */
#define _POSIX_C_SOURCE 200809L

#include "sbos.h"

#include <fcntl.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>

int sbos_collect(const char *root,
                 const char *device,
                 const struct sbos_filesystem *fs,
                 struct sbos_registry *registry)
{
    static const char *locations[] = {
        "extlinux/extlinux.conf",
        "boot/extlinux/extlinux.conf"
    };

    struct sbos_config *config;
    struct stat st;
    size_t found = 0;
    size_t entries = 0;
    int status = 0;

    if (stat(root, &st) || !S_ISDIR(st.st_mode)) {
        fprintf(stderr, "Invalid discovery directory\n");
        return -1;
    }

    config = calloc(1, sizeof(*config));
    if (!config)
        return -1;

    int rootfd = open(root, O_RDONLY | O_DIRECTORY | O_CLOEXEC);

    if (rootfd < 0) {
        free(config);
        return -1;
    }

    printf("SBOS Operating System Discovery\n");
    printf("Directory: %s\n\n", root);

    for (size_t i = 0;
         i < sizeof(locations) / sizeof(locations[0]); ++i) {
        char path[SBOS_MAX_PATH];

        int n = snprintf(path, sizeof(path),
                         "%s/%s", root, locations[i]);

        if (n < 0 || (size_t)n >= sizeof(path))
            continue;

        int fd = sbos_open_file(rootfd, locations[i]);

        if (fd < 0)
            continue;

        char fdpath[64];

        snprintf(fdpath, sizeof(fdpath),
                 "/proc/self/fd/%d", fd);

        int result = sbos_parse_extlinux(fdpath, config);

        close(fd);

        if (result) {
            fprintf(stderr, "Invalid configuration: %s\n", path);
            continue;
        }

        ++found;

        printf("Configuration: %s\n", path);
        printf("Menu: %s\n", config->title);

        for (size_t j = 0; j < config->count; ++j) {
            const struct sbos_entry *e = &config->entries[j];

            printf("[%zu] %s%s%s\n", ++entries, e->title,
                   e->is_default ? " (default)" : "",
                   e->supported ? "" : " [unsupported]");

            printf("    Kernel: %s\n", e->kernel);
            printf("    Initrd: %s\n", e->initrd);
            printf("    DTB:    %s\n", e->dtb);

            bool present = sbos_validate_entry(rootfd, e);

            printf("    Files:  %s\n",
                   present ? "present" : "missing or unsupported");

            if (registry &&
                sbos_registry_add(registry, device, locations[i],
                                  fs, e, present)) {
                fprintf(stderr, "Cannot register boot entry\n");
                status = -1;
                goto cleanup;
            }

        }

        printf("\n");
    }

    printf("Configurations: %zu\n", found);
    printf("Boot entries: %zu\n", entries);

cleanup:
    close(rootfd);
    free(config);
    return status;
}

int sbos_discover(const char *root)
{
    return sbos_collect(root, root, NULL, NULL);
}
