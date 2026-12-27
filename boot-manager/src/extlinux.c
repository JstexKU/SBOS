/* SPDX-License-Identifier: MIT */
#define _POSIX_C_SOURCE 200809L

#include "sbos.h"

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

static char *trim(char *s)
{
    while (isspace((unsigned char)*s))
        ++s;

    size_t n = strlen(s);

    while (n && isspace((unsigned char)s[n - 1]))
        s[--n] = 0;

    return s;
}

static int copy_value(char *dst, size_t size, const char *src)
{
    size_t len = strlen(src);

    if (len >= size)
        return -1;

    memcpy(dst, src, len + 1);
    return 0;
}

#define COPY(dst, src) copy_value(dst, sizeof(dst), src)

int sbos_parse_extlinux(const char *path,
                       struct sbos_config *config)
{
    FILE *file;
    char *line = NULL;
    size_t capacity = 0;
    ssize_t length;
    struct sbos_entry *entry = NULL;
    int result = -1;

    if (!path || !config)
        return -1;

    memset(config, 0, sizeof(*config));

    file = fopen(path, "r");
    if (!file)
        return -1;

    while ((length = getline(&line, &capacity, file)) >= 0) {
        char *key;
        char *value;

        if (length > 16384 ||
            memchr(line, 0, (size_t)length))
            goto out;

        key = trim(line);

        if (!*key || *key == 35)
            continue;

        value = key;

        while (*value && !isspace((unsigned char)*value))
            ++value;

        if (*value)
            *value++ = 0;

        value = trim(value);

        if (!strcasecmp(key, "LABEL")) {
            if (!*value || config->count >= SBOS_MAX_ENTRIES)
                goto out;

            for (size_t i = 0; i < config->count; ++i)
                if (!strcmp(config->entries[i].label, value))
                    goto out;

            entry = &config->entries[config->count++];
            entry->supported = true;

            if (COPY(entry->label, value) ||
                COPY(entry->title, value))
                goto out;

        } else if (!strcasecmp(key, "DEFAULT")) {
            if (COPY(config->default_label, value))
                goto out;

        } else if (!strcasecmp(key, "TIMEOUT")) {
            char *end;
            unsigned long timeout;

            errno = 0;
            timeout = strtoul(value, &end, 10);

            if (errno || !*value || *end || timeout > 864000)
                goto out;

            config->timeout = (unsigned int)timeout;

        } else if (!strcasecmp(key, "MENU")) {
            char *arg = value;

            while (*arg && !isspace((unsigned char)*arg))
                ++arg;

            if (*arg)
                *arg++ = 0;

            arg = trim(arg);

            if (!strcasecmp(value, "TITLE")) {
                if (COPY(config->title, arg))
                    goto out;
            } else if (!strcasecmp(value, "LABEL") && entry) {
                if (COPY(entry->title, arg))
                    goto out;
            } else if (entry) {
                entry->supported = false;
            }

        } else if (entry) {
            if (!strcasecmp(key, "LINUX") ||
                !strcasecmp(key, "KERNEL")) {
                if (COPY(entry->kernel, value))
                    goto out;

            } else if (!strcasecmp(key, "INITRD")) {
                if (COPY(entry->initrd, value))
                    goto out;

                if (strchr(value, 44))
                    entry->supported = false;

            } else if (!strcasecmp(key, "FDT")) {
                if (COPY(entry->dtb, value))
                    goto out;

            } else if (!strcasecmp(key, "APPEND")) {
                if (COPY(entry->cmdline, value))
                    goto out;

            } else {
                entry->supported = false;
            }
        }
    }

    if (ferror(file))
        goto out;

    for (size_t i = 0; i < config->count; ++i) {
        entry = &config->entries[i];

        if (!entry->kernel[0])
            entry->supported = false;

        entry->is_default =
            config->default_label[0] &&
            !strcmp(entry->label, config->default_label);
    }

    result = 0;

out:
    free(line);
    fclose(file);

    if (result)
        memset(config, 0, sizeof(*config));

    return result;
}
