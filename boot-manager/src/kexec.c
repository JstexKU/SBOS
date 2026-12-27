/* SPDX-License-Identifier: MIT */
#define _GNU_SOURCE

#include "sbos.h"

#include <errno.h>
#include <fcntl.h>
#include <linux/kexec.h>
#include <linux/reboot.h>
#include <string.h>
#include <stdio.h>
#include <sys/syscall.h>
#include <unistd.h>

#if defined(__aarch64__) && defined(SYS_kexec_file_load)

static bool sealed_file(int fd)
{
    int flags = fcntl(fd, F_GETFL);

    if (flags < 0 || (flags & O_ACCMODE) != O_RDONLY)
        return false;

    int seals = fcntl(fd, F_GET_SEALS);

    const int required =
        F_SEAL_WRITE |
        F_SEAL_GROW |
        F_SEAL_SHRINK |
        F_SEAL_SEAL;

    return seals >= 0 &&
           (seals & required) == required;
}

#endif

int sbos_kexec_load(const struct sbos_boot_files *files,
                    const char *cmdline)
{
#if defined(__aarch64__) && defined(SYS_kexec_file_load)

    if (!files || !cmdline ||
        !sealed_file(files->kernel_fd) ||
        !sealed_file(files->initrd_fd) ||
        !sealed_file(files->dtb_fd)) {
        errno = EINVAL;
        return -1;
    }

    size_t length = strnlen(cmdline, SBOS_MAX_CMDLINE);

    if (length >= SBOS_MAX_CMDLINE) {
        errno = E2BIG;
        return -1;
    }

    return (int)syscall(
        SYS_kexec_file_load,
        files->kernel_fd,
        files->initrd_fd,
        (unsigned long)(length + 1),
        cmdline,
        0UL);

#else

    (void)files;
    (void)cmdline;

    errno = ENOTSUP;
    return -1;

#endif
}

int sbos_kexec_unload(void)
{
#if defined(__aarch64__) && defined(SYS_kexec_file_load)

    return (int)syscall(
        SYS_kexec_file_load,
        -1,
        -1,
        0UL,
        NULL,
        (unsigned long)KEXEC_FILE_UNLOAD);

#else

    errno = ENOTSUP;
    return -1;

#endif
}


int sbos_kexec_test_load(const struct sbos_boot_files *files,
                         const char *cmdline)
{
    if (!sbos_hardware_qualified()) {
        fprintf(stderr, "Hardware qualification failed\n");
        return -1;
    }

    if (sbos_kexec_load(files, cmdline)) {
        perror("kexec_file_load");
        return -1;
    }

    puts("Native kexec_file_load: PASS");

    FILE *status = fopen("/sys/kernel/kexec_loaded", "r");

    bool loaded = false;

    if (status) {
        loaded = fgetc(status) == 49;
        fclose(status);
    }

    if (sbos_kexec_unload()) {
        perror("kexec unload");
        fprintf(stderr, "WARNING: kernel may remain loaded\n");
        return -1;
    }

    puts("Native kexec unload: PASS");

    status = fopen("/sys/kernel/kexec_loaded", "r");

    bool unloaded = false;

    if (status) {
        unloaded = fgetc(status) == 48;
        fclose(status);
    }

    printf("Loaded state verification: %s\n",
           loaded ? "PASS" : "FAIL");

    printf("Unloaded state verification: %s\n",
           unloaded ? "PASS" : "FAIL");

    puts("No kernel executed");

    return loaded && unloaded ? 0 : -1;
}


int sbos_kexec_execute(void)
{
#if defined(__aarch64__) && defined(SYS_reboot)
    FILE *status = fopen("/sys/kernel/kexec_loaded", "r");
    bool loaded = false;

    if (status) {
        loaded = fgetc(status) == 49;
        fclose(status);
    }

    if (!loaded) {
        fputs("Cannot verify loaded kernel", stderr);
        fputc(10, stderr);
        goto fail;
    }

    puts("Loaded state verification: PASS");
    puts("Boot filesystem released");
    puts("Synchronizing filesystems");
    fflush(NULL);
    sync();

    puts("Executing native kexec");
    fflush(NULL);

    syscall(SYS_reboot,
            LINUX_REBOOT_MAGIC1,
            LINUX_REBOOT_MAGIC2,
            LINUX_REBOOT_CMD_KEXEC,
            NULL);

    perror("Native kexec execute");

fail:
    if (sbos_kexec_unload())
        perror("WARNING: kexec unload");

    return -1;
#else
    errno = ENOTSUP;
    return -1;
#endif
}
