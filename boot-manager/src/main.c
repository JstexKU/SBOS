/* SPDX-License-Identifier: MIT */
#include "sbos.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char **argv)
{
    struct sbos_config *config;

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
        fprintf(stderr, "Usage: %s scan | parse <extlinux.conf> | discover <directory>\n",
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
