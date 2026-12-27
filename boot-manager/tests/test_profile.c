/* SPDX-License-Identifier: MIT */
#define _GNU_SOURCE

#include "sbos.h"

#include <assert.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static void write_profile(int rootfd,
                          const struct sbos_digests *profile,
                          bool extra)
{
    int fd = openat(rootfd, "test.profile",
                    O_WRONLY | O_CREAT | O_TRUNC, 0600);

    assert(fd >= 0);

    FILE *file = fdopen(fd, "w");
    assert(file);

    assert(fprintf(file, "%s\n%s\n%s\n%s\n",
                   profile->kernel,
                   profile->initrd,
                   profile->dtb,
                   profile->cmdline) > 0);

    if (extra)
        assert(fputs("unexpected\n", file) >= 0);

    assert(!fclose(file));
}

int main(void)
{
    char directory[] = "/tmp/sbos-profile-XXXXXX";

    assert(mkdtemp(directory));

    int rootfd = open(directory,
                      O_RDONLY | O_DIRECTORY | O_CLOEXEC);

    assert(rootfd >= 0);

    struct sbos_digests profile = {0};

    memset(profile.kernel, 97, 64);
    memset(profile.initrd, 98, 64);
    memset(profile.dtb, 99, 64);
    memset(profile.cmdline, 100, 64);

    assert(!sbos_profile_match(rootfd, &profile));
    puts("Empty trust store rejection: PASS");

    write_profile(rootfd, &profile, false);

    assert(sbos_profile_match(rootfd, &profile));
    puts("Valid trusted profile: PASS");

    struct sbos_digests modified = profile;
    modified.kernel[0] = 48;

    assert(!sbos_profile_match(rootfd, &modified));
    puts("Digest mismatch rejection: PASS");

    write_profile(rootfd, &profile, true);

    assert(!sbos_profile_match(rootfd, &profile));
    puts("Extra profile data rejection: PASS");

    modified = profile;
    modified.dtb[0] = 122;

    write_profile(rootfd, &modified, false);

    assert(!sbos_profile_match(rootfd, &modified));
    puts("Malformed profile rejection: PASS");

    write_profile(rootfd, &profile, false);

    assert(!renameat(rootfd, "test.profile",
                     rootfd, "hidden.txt"));

    assert(!symlinkat("hidden.txt",
                      rootfd, "test.profile"));

    assert(!sbos_profile_match(rootfd, &profile));
    puts("Profile symlink rejection: PASS");

    assert(!unlinkat(rootfd, "test.profile", 0));
    assert(!unlinkat(rootfd, "hidden.txt", 0));

    close(rootfd);

    assert(!rmdir(directory));

    puts("Trust store tests: PASS");

    return 0;
}
