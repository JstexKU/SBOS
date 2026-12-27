/* SPDX-License-Identifier: MIT */
#define _GNU_SOURCE

#include "sbos.h"

#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

int sbos_snapshot_file(int source, uint64_t limit)
{
    struct stat st;

    if (fstat(source, &st) ||
        !S_ISREG(st.st_mode) ||
        st.st_size <= 0 ||
        (uint64_t)st.st_size > limit)
        return -1;

    int fd = memfd_create("sbos-component",
                          MFD_CLOEXEC | MFD_ALLOW_SEALING);

    if (fd < 0)
        return -1;

    unsigned char buffer[65536];
    off_t offset = 0;

    while (offset < st.st_size) {
        off_t remaining = st.st_size - offset;

        size_t length = remaining > (off_t)sizeof(buffer)
            ? sizeof(buffer) : (size_t)remaining;

        ssize_t n = pread(source, buffer, length, offset);

        if (n < 0 && errno == EINTR)
            continue;

        if (n <= 0)
            goto fail;

        ssize_t written = 0;

        while (written < n) {
            ssize_t w = write(fd, buffer + written,
                              (size_t)(n - written));

            if (w < 0 && errno == EINTR)
                continue;

            if (w <= 0)
                goto fail;

            written += w;
        }

        offset += n;
    }

    if (fcntl(fd, F_ADD_SEALS,
              F_SEAL_WRITE |
              F_SEAL_GROW |
              F_SEAL_SHRINK |
              F_SEAL_SEAL) < 0)
        goto fail;

    char path[64];

    int n = snprintf(path, sizeof(path),
                     "/proc/self/fd/%d", fd);

    if (n < 0 || (size_t)n >= sizeof(path))
        goto fail;

    int readonly = open(path, O_RDONLY | O_CLOEXEC);

    if (readonly < 0)
        goto fail;

    close(fd);

    return readonly;

fail:
    close(fd);
    return -1;
}
