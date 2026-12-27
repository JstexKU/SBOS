/* SPDX-License-Identifier: MIT */

#include "sbos.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void sbos_registry_free(struct sbos_registry *registry)
{
    free(registry->records);
    memset(registry, 0, sizeof(*registry));
}

int sbos_registry_add(struct sbos_registry *registry,
                      const char *device,
                      const char *config_path,
                      const struct sbos_filesystem *fs,
                      const struct sbos_entry *entry,
                      bool files_present)
{
    if (strlen(device) >= SBOS_MAX_PATH ||
        strlen(config_path) >= SBOS_MAX_PATH)
        return -1;

    for (size_t i = 0; i < registry->count; ++i) {
        const struct sbos_boot_record *r = &registry->records[i];

        if (!strcmp(r->device, device) &&
            !strcmp(r->config_path, config_path) &&
            !strcmp(r->entry.label, entry->label))
            return 0;
    }

    if (registry->count >= SBOS_MAX_REGISTRY_ENTRIES)
        return -1;

    if (registry->count == registry->capacity) {
        size_t capacity = registry->capacity ?
                          registry->capacity * 2 : 8;

        if (capacity > SBOS_MAX_REGISTRY_ENTRIES)
            capacity = SBOS_MAX_REGISTRY_ENTRIES;

        void *records = realloc(
            registry->records,
            capacity * sizeof(*registry->records)
        );

        if (!records)
            return -1;

        registry->records = records;
        registry->capacity = capacity;
    }

    struct sbos_boot_record *r =
        &registry->records[registry->count];

    memset(r, 0, sizeof(*r));

    memcpy(r->device, device, strlen(device) + 1);
    memcpy(r->config_path, config_path, strlen(config_path) + 1);

    if (fs)
        r->fs = *fs;

    r->entry = *entry;
    r->files_present = files_present;
    r->bootable = false;

    ++registry->count;

    return 0;
}

static void print_safe(const char *s)
{
    while (*s) {
        unsigned char c = (unsigned char)*s++;
        putchar(c < 32 || c == 127 ? 63 : c);
    }
}

void sbos_registry_print(const struct sbos_registry *registry)
{
    printf("SBOS Boot Registry\n\n");

    for (size_t i = 0; i < registry->count; ++i) {
        const struct sbos_boot_record *r = &registry->records[i];

        printf("[%zu] ", i + 1);
        print_safe(r->entry.title);

        if (r->entry.is_default)
            printf(" (default)");

        printf("\n    Device: ");
        print_safe(r->device);

        printf("\n    UUID:   ");
        print_safe(r->fs.uuid);

        printf("\n    Config: ");
        print_safe(r->config_path);

        printf("\n    Label:  ");
        print_safe(r->entry.label);

        printf("\n    Files:  %s\n",
               r->files_present ? "present" : "missing or unsupported");

        printf("    Boot:   %s\n\n",
               r->bootable ? "ready" : "not qualified");
    }

    printf("Registered entries: %zu\n", registry->count);
}
