/* SPDX-License-Identifier: MIT */
#define _GNU_SOURCE

#include "sbos.h"

#include <dirent.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int read_profile(int fd, struct sbos_digests *profile)
{
    FILE *file = fdopen(fd, "r");

    if (!file) {
        close(fd);
        return -1;
    }

    char *fields[] = {
        profile->kernel,
        profile->initrd,
        profile->dtb,
        profile->cmdline
    };

    char line[128];
    int result = -1;

    for (size_t i = 0; i < 4; ++i) {
        if (!fgets(line, sizeof(line), file))
            goto cleanup;

        if (strlen(line) != 65 || line[64] != 10)
            goto cleanup;

        memcpy(fields[i], line, 64);
        fields[i][64] = 0;
    }

    if (fgetc(file) != EOF || ferror(file))
        goto cleanup;

    if (!sbos_digests_match(profile, profile))
        goto cleanup;

    result = 0;

cleanup:
    fclose(file);
    return result;
}

bool sbos_profile_match(int rootfd,
                        const struct sbos_digests *actual)
{
    int fd = openat(rootfd, ".",
                    O_RDONLY | O_DIRECTORY | O_CLOEXEC);

    if (fd < 0)
        return false;

    DIR *directory = fdopendir(fd);

    if (!directory) {
        close(fd);
        return false;
    }

    bool matched = false;
    struct dirent *item;

    while ((item = readdir(directory))) {
        size_t length = strlen(item->d_name);

        if (length <= 8 ||
            strcmp(item->d_name + length - 8, ".profile"))
            continue;

        int profile_fd = sbos_open_file(
            dirfd(directory), item->d_name);

        if (profile_fd < 0)
            continue;

        struct sbos_digests trusted = {0};

        if (!read_profile(profile_fd, &trusted) &&
            sbos_digests_match(actual, &trusted)) {
            matched = true;
            break;
        }
    }

    closedir(directory);
    return matched;
}
