/* SPDX-License-Identifier: MIT */
#define _POSIX_C_SOURCE 200809L

#include "sbos.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <libfdt.h>

int main(void)
{
    unsigned char data[64] = {0};

    FILE *file = tmpfile();
    assert(file);

    int fd = fileno(file);

    assert(!sbos_check_arm64_image(fd));
    assert(!sbos_check_dtb(fd));

    assert(pwrite(fd, data, sizeof(data), 0) ==
           (ssize_t)sizeof(data));

    assert(!sbos_check_arm64_image(fd));

    data[56] = 0x41;
    data[57] = 0x52;
    data[58] = 0x4d;
    data[59] = 0x64;

    assert(pwrite(fd, data, sizeof(data), 0) ==
           (ssize_t)sizeof(data));

    assert(sbos_check_arm64_image(fd));
    assert(!sbos_check_dtb(fd));

    puts("ARM64 Image header: PASS");

    memset(data, 0, sizeof(data));

    data[0] = 0xd0;
    data[1] = 0x0d;
    data[2] = 0xfe;
    data[3] = 0xed;
    data[7] = 64;
    data[23] = 17;
    data[27] = 16;

    assert(pwrite(fd, data, sizeof(data), 0) ==
           (ssize_t)sizeof(data));

    assert(!sbos_check_dtb(fd));

    puts("Malformed DTB rejection: PASS");

    unsigned char blob[4096];

    assert(!fdt_create_empty_tree(blob, sizeof(blob)));

    static const char compatible[] =
        "xunlong,orangepi-3b-v2.1\0"
        "xunlong,orangepi-3b\0"
        "rockchip,rk3566";

    assert(!fdt_setprop(blob, 0, "compatible",
                        compatible, sizeof(compatible)));

    assert(!fdt_pack(blob));

    size_t size = fdt_totalsize(blob);

    assert(!ftruncate(fd, 0));

    assert(pwrite(fd, blob, size, 0) ==
           (ssize_t)size);

    assert(sbos_check_dtb(fd));
    assert(!sbos_check_arm64_image(fd));

    puts("Full DTB validation: PASS");

    assert(sbos_dtb_compatible(
        fd, "xunlong,orangepi-3b-v2.1"));

    assert(sbos_dtb_compatible(
        fd, "rockchip,rk3566"));

    assert(!sbos_dtb_compatible(
        fd, "xunlong,orangepi-5"));

    assert(!sbos_dtb_compatible(
        fd, "xunlong,orangepi-3b-v2"));

    puts("Board compatibility: PASS");

    assert(!ftruncate(fd, (off_t)(size - 1)));
    assert(!sbos_check_dtb(fd));

    puts("Truncated DTB rejection: PASS");

    assert(!ftruncate(fd, 3 * 1024 * 1024));
    assert(!sbos_check_dtb(fd));

    puts("Oversized DTB rejection: PASS");

    fclose(file);

    puts("Image validation tests: PASS");

    return 0;
}
