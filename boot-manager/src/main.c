/* SPDX-License-Identifier: MIT */
#define _POSIX_C_SOURCE 200809L
#include "sbos.h"

#include <stdio.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>

static int boot_device(const char *device,
                       const char *config_path,
                       const char *label,
                       enum sbos_boot_mode mode)
{
#if !defined(__aarch64__)
    (void)device;
    (void)config_path;
    (void)label;
    (void)mode;

    fprintf(stderr,
            "Boot operation requires AArch64 SBOS\n");

    return EXIT_FAILURE;
#else
    if (geteuid() != 0) {
        fprintf(stderr, "Root privileges required\n");
        return EXIT_FAILURE;
    }

    int lock = open("/run/sbos-kexec.lock",
                    O_RDWR | O_CREAT | O_CLOEXEC |
                    O_NOFOLLOW, 0600);

    if (lock < 0) {
        perror("Kexec lock");
        return EXIT_FAILURE;
    }

    if (flock(lock, LOCK_EX | LOCK_NB)) {
        perror("Another SBOS boot operation");
        close(lock);
        return EXIT_FAILURE;
    }

    int result = sbos_boot_device(
        device, config_path, label, mode);

    if (!result && mode == SBOS_BOOT_EXECUTE)
        result = sbos_kexec_execute();

    close(lock);

    return result ? EXIT_FAILURE : EXIT_SUCCESS;
#endif
}

int main(int argc, char **argv)
{
    struct sbos_config *config;

    bool inspect = argc == 5 &&
                   !strcmp(argv[1], "inspect");

    bool inspect_dir = argc == 5 &&
                       !strcmp(argv[1], "inspect-dir");

    bool dry_run = argc == 6 &&
                   !strcmp(argv[1], "boot") &&
                   !strcmp(argv[2], "--dry-run");

    if (argc == 7 &&
        !strcmp(argv[1], "boot") &&
        !strcmp(argv[2], "--test-load") &&
        !strcmp(argv[3], "--inherit-dtb"))
        return boot_device(
            argv[4], argv[5], argv[6],
            SBOS_BOOT_TEST_LOAD);

    if (argc == 7 &&
        !strcmp(argv[1], "boot") &&
        !strcmp(argv[2], "--execute") &&
        !strcmp(argv[3], "--inherit-dtb"))
        return boot_device(
            argv[4], argv[5], argv[6],
            SBOS_BOOT_EXECUTE);

    if (dry_run)
        return sbos_preflight_device(
            argv[3], argv[4], argv[5]) ?
            EXIT_FAILURE : EXIT_SUCCESS;

    if (argc == 5 && !strcmp(argv[1], "preflight-dir")) {
        int rootfd = open(argv[2],
                          O_RDONLY | O_DIRECTORY | O_CLOEXEC);

        if (rootfd < 0) {
            perror("Open directory");
            return EXIT_FAILURE;
        }

        int result = sbos_preflight(
            rootfd, argv[3], argv[4]);

        close(rootfd);

        return result ? EXIT_FAILURE : EXIT_SUCCESS;
    }

    if (inspect || inspect_dir) {
        struct sbos_registry registry = {0};

        int offset = 2;
        const char *source = argv[offset];
        const char *config_path = argv[offset + 1];
        const char *label = argv[offset + 2];

        int result;

        if (inspect_dir)
            result = sbos_collect(source, source,
                                  NULL, &registry);
        else
            result = sbos_collect_device(source, &registry);

        if (!result)
            result = sbos_inspect(&registry, config_path,
                                  label, false);

        sbos_registry_free(&registry);

        return result ? EXIT_FAILURE : EXIT_SUCCESS;
    }


    if (argc == 2 && !strcmp(argv[1], "list")) {
        struct sbos_registry registry = {0};

        int result = sbos_collect_all(&registry);

        sbos_registry_print(&registry);
        sbos_registry_free(&registry);

        return result ? EXIT_FAILURE : EXIT_SUCCESS;
    }

    if (argc == 3 && !strcmp(argv[1], "list")) {
        struct sbos_registry registry = {0};

        int result = sbos_collect_device(argv[2], &registry);

        if (!result)
            sbos_registry_print(&registry);

        sbos_registry_free(&registry);

        return result ? EXIT_FAILURE : EXIT_SUCCESS;
    }

    if (argc == 3 && !strcmp(argv[1], "list-dir")) {
        struct sbos_registry registry = {0};

        int result = sbos_collect(argv[2], argv[2],
                                  NULL, &registry);

        if (!result)
            sbos_registry_print(&registry);

        sbos_registry_free(&registry);

        return result ? EXIT_FAILURE : EXIT_SUCCESS;
    }


    if (argc == 2 && !strcmp(argv[1], "scan"))
        return sbos_scan_storage() ?
               EXIT_FAILURE : EXIT_SUCCESS;

    if (argc == 3 && !strcmp(argv[1], "discover"))
        return sbos_discover(argv[2]) ?
               EXIT_FAILURE : EXIT_SUCCESS;

    if (argc == 3 && !strcmp(argv[1], "discover-device"))
        return sbos_discover_device(argv[2]) ?
               EXIT_FAILURE : EXIT_SUCCESS;

    if (argc == 2 && !strcmp(argv[1], "discover-all"))
        return sbos_discover_all() ?
               EXIT_FAILURE : EXIT_SUCCESS;

    if (argc != 3 || strcmp(argv[1], "parse")) {
        fprintf(stderr, "Usage: %s scan | parse <extlinux.conf> | discover <directory> | discover-device <device> | discover-all | list [device] | list-dir <directory>\n",
                argv[0]);
        fprintf(stderr,
                "       %s inspect <device> <config> <label>\n"
                "       %s inspect-dir <directory> <config> <label>\n"
                "       %s boot --dry-run <device> <config> <label>\n"
                "       %s boot --test-load --inherit-dtb <device> <config> <label>\n",
                argv[0], argv[0], argv[0], argv[0]);
        fprintf(stderr,
                "       %s boot --execute --inherit-dtb <device> <config> <label>\n",
                argv[0]);
        return EXIT_FAILURE;
    }

    config = calloc(1, sizeof(*config));

    if (!config)
        return EXIT_FAILURE;

    if (sbos_parse_extlinux(argv[2], config)) {
        fprintf(stderr, "Invalid or unreadable configuration\n");
        free(config);
        return EXIT_FAILURE;
    }

    printf("SBOS Boot Manager 0.1.0-dev\n");
    printf("Menu: %s\n", config->title);
    printf("Entries: %zu\n\n", config->count);

    for (size_t i = 0; i < config->count; ++i) {
        const struct sbos_entry *e = &config->entries[i];

        printf("[%zu] %s%s%s\n", i + 1, e->title,
               e->is_default ? " (default)" : "",
               e->supported ? "" : " [unsupported]");

        printf("    Label:   %s\n", e->label);
        printf("    Kernel:  %s\n", e->kernel);
        printf("    Initrd:  %s\n", e->initrd);
        printf("    DTB:     %s\n", e->dtb);
        printf("    Cmdline: %s\n\n", e->cmdline);
    }

    free(config);
    return EXIT_SUCCESS;
}
