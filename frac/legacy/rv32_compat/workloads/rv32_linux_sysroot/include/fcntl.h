#ifndef _FRAC_RV32_FCNTL_H
#define _FRAC_RV32_FCNTL_H
#include <sys/types.h>

#define AT_FDCWD (-100)
#define O_RDONLY 0
#define O_WRONLY 1
#define O_RDWR   2
#define O_CREAT  0100
#define O_TRUNC  01000
#define O_APPEND 02000

int open(const char *pathname, int flags, ...);
int openat(int dirfd, const char *pathname, int flags, mode_t mode);

#endif
