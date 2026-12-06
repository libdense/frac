#ifndef _FRAC_RV32_SYS_STAT_H
#define _FRAC_RV32_SYS_STAT_H
#include <sys/types.h>

struct stat {
    uint64_t st_dev;
    uint64_t st_ino;
    uint32_t st_mode;
    uint32_t st_nlink;
    uint32_t st_uid;
    uint32_t st_gid;
    uint64_t st_rdev;
    uint64_t __pad1;
    int64_t  st_size;
    int32_t  st_blksize;
    int32_t  __pad2;
    int64_t  st_blocks;
    uint8_t  _tail[64];
};

int fstat(int fd, struct stat *statbuf);

#endif
