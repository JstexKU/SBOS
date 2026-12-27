/* SPDX-License-Identifier: MIT */
#define _POSIX_C_SOURCE 200809L

#include "sbos.h"

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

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

#define SBOS_MAX_CONFIG_SIZE (1024U * 1024U)
#define SBOS_MAX_LINE_SIZE 16384U

#define COPY(dst, src) copy_value(dst, sizeof(dst), src)

int sbos_parse_extlinux(const char *path,
                       struct sbos_config *config)
{
    FILE *file;
    char line[SBOS_MAX_LINE_SIZE + 1];
    size_t length;
    size_t total = 0;
    unsigned int seen = 0;
    unsigned int global_seen = 0;
    struct stat st;
    struct sbos_entry *entry = NULL;
    int result = -1;

    if (!path || !config)
        return -1;

    memset(config, 0, sizeof(*config));

    file = fopen(path, "r");
    if (!file)
        return -1;

    if (fstat(fileno(file), &st) ||
        !S_ISREG(st.st_mode) ||
        st.st_size <= 0 ||
        st.st_size > (off_t)SBOS_MAX_CONFIG_SIZE)
        goto out;

    for (;;) {
        char *key;
        char *value;
        int ch;

        length = 0;

        while ((ch = fgetc(file)) != EOF) {
            if (++total > SBOS_MAX_CONFIG_SIZE)
                goto out;

            if (ch == 10)
                break;

            if (length >= SBOS_MAX_LINE_SIZE ||
                (ch < 32 && ch != 9 && ch != 13) ||
                ch == 127)
                goto out;

            line[length++] = (char)ch;
        }

        if (ch == EOF && !length)
            break;

        line[length] = 0;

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
            seen = 0;

            if (COPY(entry->label, value) ||
                COPY(entry->title, value))
                goto out;

        } else if (!strcasecmp(key, "DEFAULT")) {
            if (global_seen & 1U)
                goto out;
            global_seen |= 1U;
            if (COPY(config->default_label, value))
                goto out;

        } else if (!strcasecmp(key, "TIMEOUT")) {
            if (global_seen & 2U)
                goto out;
            global_seen |= 2U;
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
                if (global_seen & 4U)
                    goto out;
                global_seen |= 4U;
                if (COPY(config->title, arg))
                    goto out;
            } else if (!strcasecmp(value, "LABEL") && entry) {
                if (seen & 16U)
                    goto out;
                seen |= 16U;
                if (COPY(entry->title, arg))
                    goto out;
            } else if (entry) {
                entry->supported = false;
            } else {
                goto out;
            }

        } else if (entry) {
            if (!strcasecmp(key, "LINUX") ||
                !strcasecmp(key, "KERNEL")) {
                if (seen & 1U)
                    goto out;
                seen |= 1U;
                if (COPY(entry->kernel, value))
                    goto out;

            } else if (!strcasecmp(key, "INITRD")) {
                if (seen & 2U)
                    goto out;
                seen |= 2U;
                if (COPY(entry->initrd, value))
                    goto out;

                if (strchr(value, 44))
                    entry->supported = false;

            } else if (!strcasecmp(key, "FDT")) {
                if (seen & 4U)
                    goto out;
                seen |= 4U;
                if (COPY(entry->dtb, value))
                    goto out;

            } else if (!strcasecmp(key, "APPEND")) {
                if (seen & 8U)
                    goto out;
                seen |= 8U;
                if (COPY(entry->cmdline, value))
                    goto out;

            } else {
                entry->supported = false;
            }
        }
        else {
            goto out;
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
    fclose(file);

    if (result)
        memset(config, 0, sizeof(*config));

    return result;
}
