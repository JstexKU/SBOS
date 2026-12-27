/* SPDX-License-Identifier: MIT */
#define _GNU_SOURCE

#include "sbos.h"

#include <fcntl.h>
#include <stdio.h>
#include <linux/openat2.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <unistd.h>

int sbos_open_file(int rootfd, const char *path)
{
    struct stat st;

    if (!path || !*path)
        return -1;

    while (*path == 47)
        ++path;

    if (!*path)
        return -1;

    struct open_how how = {
        .flags = O_PATH | O_CLOEXEC,
        .resolve = RESOLVE_BENEATH |
                   RESOLVE_NO_SYMLINKS |
                   RESOLVE_NO_MAGICLINKS |
                   RESOLVE_NO_XDEV
    };

    int fd = (int)syscall(SYS_openat2, rootfd,
                          path, &how, sizeof(how));

    if (fd < 0)
        return -1;

    if (fstat(fd, &st) || !S_ISREG(st.st_mode) ||
        st.st_size <= 0) {
        close(fd);
        return -1;
    }

    char fdpath[64];

    int n = snprintf(fdpath, sizeof(fdpath),
                     "/proc/self/fd/%d", fd);

    if (n < 0 || (size_t)n >= sizeof(fdpath)) {
        close(fd);
        return -1;
    }

    int readfd = open(fdpath,
                      O_RDONLY | O_CLOEXEC | O_NONBLOCK);

    close(fd);

    return readfd;
}

bool sbos_validate_file(int rootfd, const char *path)
{
    int fd = sbos_open_file(rootfd, path);

    if (fd < 0)
        return false;

    close(fd);
    return true;
}

bool sbos_validate_entry(int rootfd,
                         const struct sbos_entry *entry)
{
    if (!entry || !entry->supported)
        return false;

    if (!sbos_validate_file(rootfd, entry->kernel))
        return false;

    if (entry->initrd[0] &&
        !sbos_validate_file(rootfd, entry->initrd))
        return false;

    if (entry->dtb[0] &&
        !sbos_validate_file(rootfd, entry->dtb))
        return false;

    return true;
}
