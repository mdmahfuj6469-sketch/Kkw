// language: C, file: paradise_abi.h, shared by kernel driver + userspace checker
// *swap this file for your reference kernel.h if the ioctl numbers/struct layout differ*
#ifndef PARADISE_ABI_H
#define PARADISE_ABI_H

#ifdef __KERNEL__
#include <linux/types.h>
#include <linux/ioctl.h>
typedef __u64 p_u64;
typedef __u32 p_u32;
typedef __s32 p_s32;
#else
#include <stdint.h>
#include <sys/ioctl.h>
typedef uint64_t p_u64;
typedef uint32_t p_u32;
typedef int32_t  p_s32;
#endif

#define PARADISE_MAGIC 0x50

struct paradise_rw {
    p_s32  pid;
    p_u32  pad;
    p_u64  addr;   /* target VA */
    p_u64  buf;    /* userspace buffer pointer, cast to uintptr */
    p_u64  size;
};

struct paradise_base {
    p_s32  pid;    /* in: target pid */
    p_u32  pad;
    p_u64  base;   /* out: mm->start_code */
};

struct paradise_pid {
    char   name[32]; /* in: comm name */
    p_s32  pid;      /* out: pid or 0 */
    p_s32  pad;
};

struct paradise_hwbp {
    p_s32  pid;
    p_s32  type;
    p_u64  addr;
    p_u32  len;
    p_u32  pad;
};

#define IOCTL_READ_MEM   _IOWR(PARADISE_MAGIC, 1, struct paradise_rw)
#define IOCTL_WRITE_MEM  _IOWR(PARADISE_MAGIC, 2, struct paradise_rw)
#define IOCTL_GET_BASE   _IOWR(PARADISE_MAGIC, 3, struct paradise_base)
#define IOCTL_GET_PID    _IOWR(PARADISE_MAGIC, 4, struct paradise_pid)
#define IOCTL_HWBP       _IOWR(PARADISE_MAGIC, 5, struct paradise_hwbp)

#endif
