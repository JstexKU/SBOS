/* SPDX-License-Identifier: MIT */
#include "sbos.h"

#include <blkid/blkid.h>
#include <string.h>

static void read_value(blkid_probe probe, const char *key,
                       char *dest, size_t capacity)
{
    const char *value;
    size_t length;

    if (blkid_probe_lookup_value(probe, key, &value, &length))
        return;

    if (length >= capacity)
        return;

    memcpy(dest, value, length);
    dest[length] = 0;
}

int sbos_probe_filesystem(const char *device,
                          struct sbos_filesystem *fs)
{
    blkid_probe probe;
    int result;

    memset(fs, 0, sizeof(*fs));

    probe = blkid_new_probe_from_filename(device);
    if (!probe)
        return -1;

    blkid_probe_enable_superblocks(probe, 1);

    blkid_probe_set_superblocks_flags(
        probe, BLKID_SUBLKS_TYPE |
               BLKID_SUBLKS_UUID |
               BLKID_SUBLKS_LABEL |
               BLKID_SUBLKS_USAGE);

    blkid_probe_enable_partitions(probe, 1);
    blkid_probe_set_partitions_flags(
        probe, BLKID_PARTS_ENTRY_DETAILS);

    result = blkid_do_safeprobe(probe);

    if (result == 0) {
        read_value(probe, "TYPE", fs->type, sizeof(fs->type));
        read_value(probe, "UUID", fs->uuid, sizeof(fs->uuid));
        read_value(probe, "LABEL", fs->label, sizeof(fs->label));
        read_value(probe, "USAGE", fs->usage, sizeof(fs->usage));
        read_value(probe, "PART_ENTRY_UUID",
                   fs->partuuid, sizeof(fs->partuuid));
    }

    blkid_free_probe(probe);
    return result;
}
