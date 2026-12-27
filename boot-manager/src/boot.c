/* SPDX-License-Identifier: MIT */

#include "sbos.h"

#include <stdio.h>
#include <string.h>

static void print_field(const char *name, const char *value)
{
    printf("%-14s", name);

    while (*value) {
        unsigned char c = (unsigned char)*value++;
        putchar(c < 32 || c == 127 ? 63 : c);
    }

    putchar(10);
}

int sbos_inspect(const struct sbos_registry *registry,
                 const char *config_path,
                 const char *label,
                 bool dry_run)
{
    const struct sbos_boot_record *record = NULL;

    for (size_t i = 0; i < registry->count; ++i) {
        const struct sbos_boot_record *r = &registry->records[i];

        if (strcmp(r->entry.label, label) ||
            strcmp(r->config_path, config_path))
            continue;

        if (record) {
            fprintf(stderr, "Ambiguous boot entry\n");
            return -1;
        }

        record = r;
    }

    if (!record) {
        fprintf(stderr, "Boot entry not found\n");
        return -1;
    }

    const struct sbos_entry *e = &record->entry;

    printf("\nSBOS %s\n\n",
           dry_run ? "Boot Dry Run" : "Boot Entry Inspection");

    print_field("Title:", e->title);
    print_field("Label:", e->label);
    print_field("Device:", record->device);
    print_field("Filesystem:", record->fs.type);
    print_field("UUID:", record->fs.uuid);
    print_field("PARTUUID:", record->fs.partuuid);
    print_field("Config:", record->config_path);
    print_field("Kernel:", e->kernel);
    print_field("Initrd:", e->initrd);
    print_field("DTB:", e->dtb);
    print_field("Command line:", e->cmdline);

    printf("Default:      %s\n",
           e->is_default ? "yes" : "no");

    printf("Supported:    %s\n",
           e->supported ? "yes" : "no");

    printf("Files:        %s\n",
           record->files_present ? "present" : "missing or unsupported");

    printf("Qualified:    %s\n",
           record->bootable ? "yes" : "no");

    if (!dry_run)
        return 0;

    printf("\nRequested execution method: kexec_file_load\n");

    if (!e->supported || !record->files_present) {
        printf("Preflight: FAILED\n");
        return -1;
    }

    printf("Discovery checks: PASS\n");
    printf("Hardware qualification: PENDING\n");
    printf("Execution: BLOCKED\n");
    printf("No kernel loaded or executed\n");

    return -1;
}
