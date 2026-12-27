/* SPDX-License-Identifier: MIT */
#define _GNU_SOURCE

#include "sbos.h"

#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

static bool valid_digest(const char digest[65])
{
    if (digest[64] != 0)
        return false;

    for (size_t i = 0; i < 64; ++i) {
        if (!digest[i] ||
            !strchr("0123456789abcdef", digest[i]))
            return false;
    }

    return true;
}

static bool digest_match(const char actual[65],
                         const char trusted[65])
{
    return valid_digest(actual) &&
           valid_digest(trusted) &&
           !memcmp(actual, trusted, 64);
}

bool sbos_digests_match(const struct sbos_digests *actual,
                        const struct sbos_digests *trusted)
{
    if (!actual || !trusted)
        return false;

    return digest_match(actual->kernel, trusted->kernel) &&
           digest_match(actual->initrd, trusted->initrd) &&
           digest_match(actual->dtb, trusted->dtb) &&
           digest_match(actual->cmdline, trusted->cmdline);
}

int sbos_digest_cmdline(const char *cmdline, char digest[65])
{
    if (!cmdline)
        return -1;

    size_t length = strlen(cmdline);

    if (length >= SBOS_MAX_CMDLINE)
        return -1;

    int fd = memfd_create("sbos-cmdline", MFD_CLOEXEC);

    if (fd < 0)
        return -1;

    int result = -1;

    if (write(fd, cmdline, length) == (ssize_t)length)
        result = sbos_sha256_fd(fd, digest);

    close(fd);

    return result;
}
