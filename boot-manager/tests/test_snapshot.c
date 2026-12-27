/* SPDX-License-Identifier: MIT */
#define _GNU_SOURCE

#include "sbos.h"

#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

int main(void)
{
    FILE *file = tmpfile();
    assert(file);

    int source = fileno(file);

    assert(write(source, "abc", 3) == 3);

    int fd = sbos_snapshot_file(source, 1024);
    assert(fd >= 0);

    assert((fcntl(fd, F_GETFL) & O_ACCMODE) == O_RDONLY);
    puts("Read-only snapshot descriptor: PASS");

    const int required = F_SEAL_WRITE | F_SEAL_GROW |
                         F_SEAL_SHRINK | F_SEAL_SEAL;

    int seals = fcntl(fd, F_GET_SEALS);

    assert(seals >= 0);
    assert((seals & required) == required);

    puts("Immutable snapshot seals: PASS");

    char digest[65];

    assert(!sbos_sha256_fd(fd, digest));

    assert(!strcmp(digest,
        "ba7816bf8f01cfea414140de5dae2223"
        "b00361a396177a9cb410ff61f20015ad"));

    puts("SHA256 known vector: PASS");

    assert(pwrite(source, "xyz", 3, 0) == 3);

    assert(!sbos_sha256_fd(fd, digest));

    assert(!strcmp(digest,
        "ba7816bf8f01cfea414140de5dae2223"
        "b00361a396177a9cb410ff61f20015ad"));

    puts("Source modification isolation: PASS");

    errno = 0;
    assert(pwrite(fd, "xyz", 3, 0) == -1);
    assert(errno == EBADF);

    puts("Snapshot write protection: PASS");

    assert(ftruncate(fd, 0) == -1);
    assert(ftruncate(fd, 4096) == -1);

    puts("Snapshot size protection: PASS");

    assert(sbos_snapshot_file(source, 2) == -1);

    puts("Snapshot size limit: PASS");

    close(fd);
    fclose(file);

    puts("Snapshot tests: PASS");

    return 0;
}
