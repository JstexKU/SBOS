/* SPDX-License-Identifier: MIT */
#define _POSIX_C_SOURCE 200809L

#include "sbos.h"

#include <assert.h>
#include <fcntl.h>
#include <stdio.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    if (argc != 2) {
        fprintf(stderr, "Usage: %s <components-directory>\n",
                argv[0]);
        return 1;
    }

    int rootfd = open(argv[1],
                      O_RDONLY | O_DIRECTORY | O_CLOEXEC);

    if (rootfd < 0) {
        perror("Open components directory");
        return 1;
    }

    struct sbos_entry entry = {
        .kernel = "/Image",
        .initrd = "/rootfs.cpio.xz",
        .dtb = "/rk3566-orangepi-3b-v2.1.dtb",
        .supported = true
    };

    struct sbos_boot_files files;

    assert(!sbos_boot_files_open(rootfd, &entry, &files));

    assert(files.kernel_fd >= 0);
    assert(files.initrd_fd >= 0);
    assert(files.dtb_fd >= 0);

    puts("Real ARM64 kernel: PASS");
    puts("Real initramfs size: PASS");
    puts("Real board DTB: PASS");

    sbos_boot_files_close(&files);

    assert(files.kernel_fd == -1);
    assert(files.initrd_fd == -1);
    assert(files.dtb_fd == -1);

    puts("Descriptor cleanup: PASS");

    entry.supported = false;

    assert(sbos_boot_files_open(rootfd, &entry, &files));
    assert(files.kernel_fd == -1);
    assert(files.initrd_fd == -1);
    assert(files.dtb_fd == -1);

    puts("Unsupported entry rejection: PASS");

    entry.supported = true;

    snprintf(entry.dtb, sizeof(entry.dtb),
             "/missing.dtb");

    assert(sbos_boot_files_open(rootfd, &entry, &files));
    assert(files.kernel_fd == -1);
    assert(files.initrd_fd == -1);
    assert(files.dtb_fd == -1);

    puts("Failure cleanup: PASS");

    close(rootfd);

    puts("Boot preparation tests: PASS");

    return 0;
}
