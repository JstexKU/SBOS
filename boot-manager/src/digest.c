/* SPDX-License-Identifier: MIT */
#define _GNU_SOURCE

#include "sbos.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

static int normalize_fd(int fd)
{
    if (fd < 0 || fd > STDERR_FILENO)
        return fd;

    int replacement = fcntl(fd, F_DUPFD_CLOEXEC, 3);

    close(fd);

    return replacement;
}

int sbos_sha256_fd(int fd, char digest[65])
{
    int channel[2];
    char path[64];

    digest[0] = 0;

    snprintf(path, sizeof(path), "/proc/self/fd/%d", fd);

    int input = normalize_fd(open(path, O_RDONLY | O_CLOEXEC));

    if (input < 0)
        return -1;

    if (pipe2(channel, O_CLOEXEC)) {
        close(input);
        return -1;
    }

    channel[0] = normalize_fd(channel[0]);
    channel[1] = normalize_fd(channel[1]);

    if (channel[0] < 0 || channel[1] < 0) {
        close(input);

        if (channel[0] >= 0)
            close(channel[0]);

        if (channel[1] >= 0)
            close(channel[1]);

        return -1;
    }

    pid_t pid = fork();

    if (pid < 0) {
        close(input);
        close(channel[0]);
        close(channel[1]);
        return -1;
    }

    if (pid == 0) {
        close(channel[0]);

        if (dup2(input, STDIN_FILENO) < 0 ||
            dup2(channel[1], STDOUT_FILENO) < 0)
            _exit(126);

        if (input != STDIN_FILENO)
            close(input);

        if (channel[1] != STDOUT_FILENO)
            close(channel[1]);

        char *const argv[] = {
            "sha256sum", NULL
        };

        char *const envp[] = {
            "LC_ALL=C", "PATH=/usr/bin:/bin", NULL
        };

        execve("/usr/bin/sha256sum", argv, envp);
        _exit(127);
    }

    close(input);
    close(channel[1]);

    char output[128];
    size_t used = 0;
    bool valid = true;

    for (;;) {
        char buffer[128];

        ssize_t n = read(channel[0], buffer, sizeof(buffer));

        if (n < 0 && errno == EINTR)
            continue;

        if (n < 0) {
            valid = false;
            break;
        }

        if (!n)
            break;

        if ((size_t)n > sizeof(output) - used) {
            valid = false;
            continue;
        }

        memcpy(output + used, buffer, (size_t)n);
        used += (size_t)n;
    }

    close(channel[0]);

    int status;
    pid_t waited;

    do {
        waited = waitpid(pid, &status, 0);
    } while (waited < 0 && errno == EINTR);

    if (waited != pid ||
        !WIFEXITED(status) ||
        WEXITSTATUS(status) ||
        !valid ||
        used != 68 ||
        memcmp(output + 64, "  -\n", 4))
        return -1;

    for (size_t i = 0; i < 64; ++i) {
        if (!strchr("0123456789abcdef", output[i]) ||
            !output[i])
            return -1;
    }

    memcpy(digest, output, 64);
    digest[64] = 0;

    return 0;
}
