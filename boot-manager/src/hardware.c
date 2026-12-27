/* SPDX-License-Identifier: MIT */
#define _GNU_SOURCE

#include "sbos.h"

#include <stdio.h>
#include <string.h>

#if defined(__aarch64__)

static bool read_text(const char *path,
                      char *buffer,
                      size_t size)
{
    FILE *file = fopen(path, "r");

    if (!file)
        return false;

    size_t n = fread(buffer, 1, size - 1, file);

    bool valid = !ferror(file) && feof(file);

    fclose(file);

    if (!valid || !n)
        return false;

    buffer[n] = 0;

    while (n && (buffer[n - 1] == 10 ||
                 buffer[n - 1] == 13))
        buffer[--n] = 0;

    return true;
}

static bool value_equals(const char *path,
                         const char *expected)
{
    char buffer[128];

    return read_text(path, buffer, sizeof(buffer)) &&
           !strcmp(buffer, expected);
}

static bool lpi_disabled(void)
{
    char cmdline[16384];

    if (!read_text("/proc/cmdline",
                   cmdline, sizeof(cmdline)))
        return false;

    char *save = NULL;
    unsigned int matches = 0;

    const char prefix[] = "irqchip.gicv3_nolpi";

    for (char *token = strtok_r(cmdline, " \t", &save);
         token;
         token = strtok_r(NULL, " \t", &save)) {

        if (!strncmp(token, prefix, sizeof(prefix) - 1)) {
            if (strcmp(token, "irqchip.gicv3_nolpi=1"))
                return false;

            ++matches;
        }
    }

    return matches == 1;
}

static bool live_board_compatible(void)
{
    static const char expected[] =
        "xunlong,orangepi-3b-v2.1";

    char buffer[4096];

    FILE *file = fopen("/proc/device-tree/compatible", "rb");

    if (!file)
        return false;

    size_t n = fread(buffer, 1, sizeof(buffer), file);
    bool valid = !ferror(file) && feof(file);

    fclose(file);

    if (!valid || !n || buffer[n - 1] != 0)
        return false;

    bool matched = false;
    size_t offset = 0;

    while (offset < n) {
        size_t len = strnlen(buffer + offset, n - offset);

        if (!len || len == n - offset)
            return false;

        if (len == sizeof(expected) - 1 &&
            !memcmp(buffer + offset, expected, len))
            matched = true;

        offset += len + 1;
    }

    return matched;
}

static bool report(const char *name, bool valid)
{
    printf("%-32s %s\n", name,
           valid ? "PASS" : "FAIL");

    return valid;
}

#endif

bool sbos_hardware_qualified(void)
{
#if defined(__aarch64__)

    bool valid = true;

    valid &= report("Live board DTB:",
                    live_board_compatible());

    valid &= report("GIC LPI boot parameter:",
                    lpi_disabled());

    valid &= report("PCIe handoff ABI:",
        value_equals(
            "/sys/module/pcie_dw_rockchip/parameters/"
            "sbos_handoff_version", "1"));

    valid &= report("Kernel taint:",
        value_equals("/proc/sys/kernel/tainted", "0"));

    valid &= report("Kexec enabled:",
        value_equals("/proc/sys/kernel/kexec_load_disabled",
                     "0"));

    valid &= report("Kexec slot empty:",
        value_equals("/sys/kernel/kexec_loaded", "0"));

    return valid;

#else

    puts("Hardware qualification: unsupported architecture");

    return false;

#endif
}
