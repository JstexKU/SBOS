/* SPDX-License-Identifier: MIT */
#define _POSIX_C_SOURCE 200809L

#include "sbos.h"

#include <stdint.h>
#include <stdlib.h>
#include <libfdt.h>
#include <sys/stat.h>
#include <unistd.h>

bool sbos_check_arm64_image(int fd)
{
    unsigned char header[64];
    struct stat st;

    if (fstat(fd, &st) || !S_ISREG(st.st_mode))
        return false;

    if (st.st_size < (off_t)sizeof(header))
        return false;

    if (pread(fd, header, sizeof(header), 0) !=
        (ssize_t)sizeof(header))
        return false;

    return header[56] == 0x41 &&
           header[57] == 0x52 &&
           header[58] == 0x4d &&
           header[59] == 0x64;
}

#define SBOS_MAX_DTB_SIZE (2U * 1024U * 1024U)

static void *load_dtb(int fd)
{
    struct stat st;

    if (fstat(fd, &st) || !S_ISREG(st.st_mode))
        return NULL;

    if (st.st_size < (off_t)sizeof(struct fdt_header) ||
        st.st_size > (off_t)SBOS_MAX_DTB_SIZE)
        return NULL;

    size_t size = (size_t)st.st_size;
    void *blob = malloc(size);

    if (!blob)
        return NULL;

    if (pread(fd, blob, size, 0) != (ssize_t)size ||
        fdt_check_full(blob, size)) {
        free(blob);
        return NULL;
    }

    return blob;
}

bool sbos_check_dtb(int fd)
{
    void *blob = load_dtb(fd);

    if (!blob)
        return false;

    free(blob);
    return true;
}

bool sbos_dtb_compatible(int fd, const char *compatible)
{
    void *blob = load_dtb(fd);

    if (!blob)
        return false;

    bool result =
        fdt_node_check_compatible(blob, 0, compatible) == 0;

    free(blob);
    return result;
}
