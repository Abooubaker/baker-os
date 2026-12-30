#define _POSIX_C_SOURCE 200809L
#include "robotics.h"
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#ifndef BAKER_PREFIX
#define BAKER_PREFIX "/usr"
#endif
#define PACMAN BAKER_PREFIX "/bin/pacman"
#define SUDO BAKER_PREFIX "/bin/sudo"

static const char usage[] =
    "Baker OS for Arch Linux\n"
    "  baker setup [--dry-run]              Install CLI tools\n"
    "  baker bench robotics                 Run a synthetic CPU contention test\n"
    "  baker monitor                        Open btop\n"
    "  baker windows check SYSTEM_ROOT EFI_ROOT\n"
    "    Inspect mounted Windows and EFI volumes without changing them.";

static int inspect_volume(const char *root, const char *const files[])
{
    int dir = open(root, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (dir < 0) {
        perror(root);
        return 1;
    }
    int failed = 0;
    for (size_t i = 0; files[i]; ++i) {
        struct stat st;
        int present = fstatat(dir, files[i], &st, AT_SYMLINK_NOFOLLOW) == 0
                      && S_ISREG(st.st_mode) && st.st_size > 0;
        printf("[%s] %s/%s\n", present ? "found" : "missing or inaccessible",
               root, files[i]);
        failed |= !present;
    }
    close(dir);
    return failed;
}

static int check_windows(const char *system, const char *efi)
{
    static const char *const system_files[] = {
        "Windows/System32/ntoskrnl.exe", "Windows/System32/winload.efi",
        "Windows/System32/config/SYSTEM", "Windows/System32/smss.exe", NULL
    };
    static const char *const efi_files[] = {
        "EFI/Microsoft/Boot/bootmgfw.efi", "EFI/Microsoft/Boot/BCD", NULL
    };
    int failed = inspect_volume(system, system_files);
    failed |= inspect_volume(efi, efi_files);
    puts("File presence only. Signatures, drivers and bootability are unverified.");
    return failed;
}

int main(int argc, char **argv)
{
    if (argc == 1 || (argc == 2 && !strcmp(argv[1], "--help"))) {
        puts(usage);
        return 0;
    }
    if (argc == 5 && !strcmp(argv[1], "windows") && !strcmp(argv[2], "check"))
        return check_windows(argv[3], argv[4]);
    if (geteuid() == 0) {
        fputs("Run baker as your desktop user. Setup invokes sudo when needed.\n", stderr);
        return 1;
    }
    if (argc == 3 && !strcmp(argv[1], "bench") && !strcmp(argv[2], "robotics"))
        return robotics_benchmark();
    if ((argc == 2 || (argc == 3 && !strcmp(argv[2], "--dry-run")))
        && !strcmp(argv[1], "setup")) {
        const char *args[] = {SUDO, PACMAN, "-S", "--needed", "--",
                              "btop", "fd", "fzf", "ripgrep", NULL};
        if (argc == 3) {
            for (size_t i = 0; args[i]; ++i)
                printf("%s%s", i ? " " : "", args[i]);
            puts("");
            return 0;
        }
        execv(SUDO, (char *const *)args);
        perror(SUDO);
        return 1;
    }
    if (argc == 2 && !strcmp(argv[1], "monitor")) {
        execl(BAKER_PREFIX "/bin/btop", "btop", (char *)NULL);
        perror("btop");
        return 1;
    }
    fprintf(stderr, "%s\n", usage);
    return 2;
}
