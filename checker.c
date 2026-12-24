// language: C, file: checker.c, target: aarch64 Android, clang
// prints: [+] Driver connected / [+] Address / [+] Driver closed
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include "paradise_abi.h"

int main(void)
{
    char path[128], name[64] = {0};
    const char *env = getenv("PARADISE_DEV");
    int fd, pid = getpid();
    struct paradise_base pb;
    struct paradise_rw   rw;
    unsigned long val = 0;

    if (env) {
        strncpy(name, env, sizeof(name) - 1);
    } else {
        FILE *f = fopen("/data/local/tmp/.paradise_dev", "r");
        if (f) { if (fgets(name, sizeof(name), f)) name[strcspn(name, "\n")] = 0; fclose(f); }
    }
    if (!name[0]) { fprintf(stderr, "no device name (set PARADISE_DEV or run loader)\n"); return 1; }

    snprintf(path, sizeof(path), "/dev/%s", name);
    fd = open(path, O_RDWR);
    if (fd < 0) { perror("open"); return 1; }
    printf("[+] Driver connected\n");

    memset(&pb, 0, sizeof(pb));
    pb.pid = pid;
    if (ioctl(fd, IOCTL_GET_BASE, &pb) == 0)
        printf("[+] Address: 0x%llx\n", (unsigned long long)pb.base);
    else
        printf("[!] GET_BASE failed\n");

    memset(&rw, 0, sizeof(rw));
    rw.pid  = pid;
    rw.addr = pb.base;
    rw.buf  = (p_u64)(uintptr_t)&val;
    rw.size = sizeof(val);
    if (ioctl(fd, IOCTL_READ_MEM, &rw) == (long)sizeof(val))
        printf("[+] Read: 0x%lx\n", val);

    close(fd);
    printf("[+] Driver closed\n");
    return 0;
}
