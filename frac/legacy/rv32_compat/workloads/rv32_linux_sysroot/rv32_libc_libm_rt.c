// ============================================================================
// rv32_libc_libm_rt.c — Self-contained RV32IMA Linux Syscall Runtime, C99
//                       stdio/stdlib/string, IEEE-754 Soft-Float, and libm
//
// Targets unmodified standard C programs compiled with:
//   clang --target=riscv32-unknown-linux-gnu -march=rv32ima -mabi=ilp32
// Works identically on `frac run` (ELF32) and inside booted Linux 6.5.12 (bFLT).
// ============================================================================

#include <stdint.h>
#include <stddef.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/utsname.h>
#include <sys/ioctl.h>

extern int main(int argc, char **argv, char **envp);

// Standard RISC-V Linux ELF/bFLT Process Entry Point
__attribute__((naked, section(".text.start"))) void _start(void) {
    __asm__ volatile(
        ".option push\n"
        ".option norelax\n"
        "lw   a0, 0(sp)\n"
        "addi a1, sp, 4\n"
        "slli t0, a0, 2\n"
        "add  a2, a1, t0\n"
        "addi a2, a2, 4\n"
        "andi sp, sp, -16\n"
        "call main\n"
        "li   a7, 94\n"
        "ecall\n"
        "1: j 1b\n"
        ".option pop\n"
    );
}

static inline long __syscall6(long n, long a0, long a1, long a2, long a3, long a4, long a5) {
    register long r_a7 __asm__("a7") = n;
    register long r_a0 __asm__("a0") = a0;
    register long r_a1 __asm__("a1") = a1;
    register long r_a2 __asm__("a2") = a2;
    register long r_a3 __asm__("a3") = a3;
    register long r_a4 __asm__("a4") = a4;
    register long r_a5 __asm__("a5") = a5;
    __asm__ volatile("ecall"
                     : "+r"(r_a0)
                     : "r"(r_a7), "r"(r_a1), "r"(r_a2), "r"(r_a3), "r"(r_a4), "r"(r_a5)
                     : "memory");
    return r_a0;
}

// ---- Linux RISC-V 32-bit Syscall Wrappers ----

ssize_t read(int fd, void *buf, size_t count) {
    long r = __syscall6(63, fd, (long)buf, (long)count, 0, 0, 0);
    return (r < 0) ? -1 : (ssize_t)r;
}

ssize_t write(int fd, const void *buf, size_t count) {
    long r = __syscall6(64, fd, (long)buf, (long)count, 0, 0, 0);
    return (r < 0) ? -1 : (ssize_t)r;
}

int openat(int dirfd, const char *pathname, int flags, mode_t mode) {
    long r = __syscall6(56, dirfd, (long)pathname, flags, (long)mode, 0, 0);
    return (r < 0) ? -1 : (int)r;
}

int open(const char *pathname, int flags, ...) {
    mode_t mode = 0644;
    return openat(AT_FDCWD, pathname, flags, mode);
}

int close(int fd) {
    long r = __syscall6(57, fd, 0, 0, 0, 0, 0);
    return (r < 0) ? -1 : 0;
}

off_t lseek(int fd, off_t offset, int whence) {
    uint64_t res = 0;
    int32_t hi = (offset < 0) ? -1 : 0;
    long r = __syscall6(62, fd, hi, (long)(uint32_t)offset, (long)&res, whence, 0);
    if (r < 0) return (off_t)-1;
    return (off_t)res;
}

char *getcwd(char *buf, size_t size) {
    long r = __syscall6(17, (long)buf, (long)size, 0, 0, 0, 0);
    return (r < 0) ? NULL : buf;
}

int fstat(int fd, struct stat *statbuf) {
    long r = __syscall6(80, fd, (long)statbuf, 0, 0, 0, 0);
    return (r < 0) ? -1 : 0;
}

int uname(struct utsname *buf) {
    long r = __syscall6(160, (long)buf, 0, 0, 0, 0, 0);
    return (r < 0) ? -1 : 0;
}

int ioctl(int fd, unsigned long request, void *argp) {
    long r = __syscall6(29, fd, (long)request, (long)argp, 0, 0, 0);
    return (r < 0) ? -1 : (int)r;
}

void *mmap(void *addr, size_t length, int prot, int flags, int fd, off_t offset) {
    long r = __syscall6(222, (long)addr, (long)length, prot, flags, fd, (long)((uint32_t)offset >> 12));
    if ((unsigned long)r >= 0xFFFFF000ul) return MAP_FAILED;
    return (void *)r;
}

int munmap(void *addr, size_t length) {
    long r = __syscall6(215, (long)addr, (long)length, 0, 0, 0, 0);
    return (r < 0) ? -1 : 0;
}

int clock_gettime(int clk_id, struct timespec *tp) {
    long r = __syscall6(403, clk_id, (long)tp, 0, 0, 0, 0);
    return (r < 0) ? -1 : 0;
}

time_t time(time_t *tloc) {
    struct timespec ts;
    ts.tv_sec = 0; ts.tv_nsec = 0;
    clock_gettime(CLOCK_REALTIME, &ts);
    if (tloc) *tloc = ts.tv_sec;
    return ts.tv_sec;
}

void exit(int status) {
    __syscall6(94, status, 0, 0, 0, 0, 0);
    for (;;) {}
}

void abort(void) {
    exit(134);
}

// ---- String & Memory Primitives ----

void *memcpy(void *dest, const void *src, size_t n) {
    uint8_t *d = (uint8_t *)dest;
    const uint8_t *s = (const uint8_t *)src;
    while (n--) *d++ = *s++;
    return dest;
}

void *memmove(void *dest, const void *src, size_t n) {
    uint8_t *d = (uint8_t *)dest;
    const uint8_t *s = (const uint8_t *)src;
    if (d < s) {
        while (n--) *d++ = *s++;
    } else if (d > s) {
        d += n; s += n;
        while (n--) *--d = *--s;
    }
    return dest;
}

void *memset(void *s, int c, size_t n) {
    uint8_t *p = (uint8_t *)s;
    uint8_t v = (uint8_t)c;
    while (n--) *p++ = v;
    return s;
}

int memcmp(const void *s1, const void *s2, size_t n) {
    const uint8_t *a = (const uint8_t *)s1;
    const uint8_t *b = (const uint8_t *)s2;
    while (n--) {
        if (*a != *b) return (int)*a - (int)*b;
        a++; b++;
    }
    return 0;
}

size_t strlen(const char *s) {
    const char *p = s;
    while (*p) p++;
    return (size_t)(p - s);
}

int strcmp(const char *s1, const char *s2) {
    while (*s1 && (*s1 == *s2)) { s1++; s2++; }
    return (int)(unsigned char)*s1 - (int)(unsigned char)*s2;
}

int strncmp(const char *s1, const char *s2, size_t n) {
    while (n && *s1 && (*s1 == *s2)) { s1++; s2++; n--; }
    return n ? ((int)(unsigned char)*s1 - (int)(unsigned char)*s2) : 0;
}

char *strcpy(char *dest, const char *src) {
    char *d = dest;
    while ((*d++ = *src++) != '\0') {}
    return dest;
}

char *strncpy(char *dest, const char *src, size_t n) {
    size_t i = 0;
    for (; i < n && src[i] != '\0'; ++i) dest[i] = src[i];
    for (; i < n; ++i) dest[i] = '\0';
    return dest;
}

char *strchr(const char *s, int c) {
    char ch = (char)c;
    while (*s) {
        if (*s == ch) return (char *)s;
        s++;
    }
    return (ch == '\0') ? (char *)s : NULL;
}

char *strstr(const char *haystack, const char *needle) {
    size_t nl = strlen(needle);
    if (nl == 0) return (char *)haystack;
    for (; *haystack; ++haystack) {
        if (*haystack == *needle && strncmp(haystack, needle, nl) == 0) {
            return (char *)haystack;
        }
    }
    return NULL;
}

// ---- Allocator (`mmap2`-backed so it works on both MMU and nommu Linux!) ----

typedef struct {
    size_t map_bytes;
    size_t user_bytes;
} MmapAllocHdr;

static uint8_t *g_arena_cur = NULL;
static uint8_t *g_arena_end = NULL;

void *malloc(size_t size) {
    if (size == 0) size = 16;
    size_t aligned = (size + 15u) & ~15u;
    size_t total = sizeof(MmapAllocHdr) + aligned;

    if (total <= 8192u) {
        if (!g_arena_cur || (size_t)(g_arena_end - g_arena_cur) < total) {
            size_t chunk = 65536u;
            void *m = mmap(NULL, chunk, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
            if (m == MAP_FAILED) return NULL;
            g_arena_cur = (uint8_t *)m;
            g_arena_end = g_arena_cur + chunk;
        }
        MmapAllocHdr *h = (MmapAllocHdr *)g_arena_cur;
        g_arena_cur += total;
        h->map_bytes = 0; // arena-suballocated
        h->user_bytes = size;
        return (void *)(h + 1);
    }

    size_t map_len = (total + 4095u) & ~4095u;
    void *m = mmap(NULL, map_len, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (m == MAP_FAILED) return NULL;
    MmapAllocHdr *h = (MmapAllocHdr *)m;
    h->map_bytes = map_len;
    h->user_bytes = size;
    return (void *)(h + 1);
}

void *calloc(size_t nmemb, size_t size) {
    size_t total = nmemb * size;
    void *p = malloc(total);
    if (p) memset(p, 0, total);
    return p;
}

void free(void *ptr) {
    if (!ptr) return;
    MmapAllocHdr *h = ((MmapAllocHdr *)ptr) - 1;
    if (h->map_bytes > 0) {
        munmap((void *)h, h->map_bytes);
    }
}

void *realloc(void *ptr, size_t size) {
    if (!ptr) return malloc(size);
    if (size == 0) { free(ptr); return NULL; }
    MmapAllocHdr *h = ((MmapAllocHdr *)ptr) - 1;
    if (size <= h->user_bytes) return ptr;
    void *np = malloc(size);
    if (np) {
        memcpy(np, ptr, h->user_bytes);
        free(ptr);
    }
    return np;
}

// ---- Standard Library Helpers ----

int abs(int x) { return (x < 0) ? -x : x; }

long strtol(const char *nptr, char **endptr, int base) {
    const char *p = nptr;
    while (*p == ' ' || *p == '\t' || *p == '\n') p++;
    int neg = 0;
    if (*p == '-') { neg = 1; p++; }
    else if (*p == '+') { p++; }
    if ((base == 0 || base == 16) && p[0] == '0' && (p[1] == 'x' || p[1] == 'X')) {
        base = 16; p += 2;
    } else if (base == 0) {
        base = (*p == '0') ? 8 : 10;
    }
    unsigned long acc = 0;
    while (*p) {
        int d = -1;
        if (*p >= '0' && *p <= '9') d = *p - '0';
        else if (*p >= 'a' && *p <= 'z') d = *p - 'a' + 10;
        else if (*p >= 'A' && *p <= 'Z') d = *p - 'A' + 10;
        if (d < 0 || d >= base) break;
        acc = acc * (unsigned long)base + (unsigned long)d;
        p++;
    }
    if (endptr) *endptr = (char *)p;
    return neg ? -(long)acc : (long)acc;
}

unsigned long strtoul(const char *nptr, char **endptr, int base) {
    return (unsigned long)strtol(nptr, endptr, base);
}

int atoi(const char *nptr) { return (int)strtol(nptr, NULL, 10); }

static uint32_t g_rand_state = 123456789u;
void srand(unsigned int seed) { g_rand_state = seed ? seed : 1u; }
int rand(void) {
    g_rand_state = g_rand_state * 1103515245u + 12345u;
    return (int)((g_rand_state >> 1u) & 0x7fffffffu);
}

void qsort(void *base, size_t nmemb, size_t size, int (*compar)(const void *, const void *)) {
    uint8_t *arr = (uint8_t *)base;
    uint8_t tmp[64];
    for (size_t i = 1; i < nmemb; ++i) {
        size_t j = i;
        while (j > 0 && compar(arr + (j - 1) * size, arr + j * size) > 0) {
            uint8_t *a = arr + (j - 1) * size;
            uint8_t *b = arr + j * size;
            size_t rem = size;
            size_t off = 0;
            while (rem > 0) {
                size_t chunk = (rem > sizeof(tmp)) ? sizeof(tmp) : rem;
                memcpy(tmp, a + off, chunk);
                memcpy(a + off, b + off, chunk);
                memcpy(b + off, tmp, chunk);
                off += chunk;
                rem -= chunk;
            }
            j--;
        }
    }
}

// ---- 64-bit Integer Division & Shift Compiler-RT Builtins ----

uint64_t __udivmoddi4(uint64_t num, uint64_t den, uint64_t *rem_out) {
    if (den == 0) return 0;
    uint64_t quot = 0, qbit = 1;
    while ((int64_t)den >= 0) {
        den <<= 1;
        qbit <<= 1;
    }
    while (qbit) {
        if (den <= num) {
            num -= den;
            quot += qbit;
        }
        den >>= 1;
        qbit >>= 1;
    }
    if (rem_out) *rem_out = num;
    return quot;
}

uint64_t __udivdi3(uint64_t a, uint64_t b) { return __udivmoddi4(a, b, NULL); }
uint64_t __umoddi3(uint64_t a, uint64_t b) { uint64_t r = 0; __udivmoddi4(a, b, &r); return r; }

int64_t __divdi3(int64_t a, int64_t b) {
    int neg = (a < 0) ^ (b < 0);
    uint64_t ua = (a < 0) ? (0ull - (uint64_t)a) : (uint64_t)a;
    uint64_t ub = (b < 0) ? (0ull - (uint64_t)b) : (uint64_t)b;
    uint64_t q = __udivmoddi4(ua, ub, NULL);
    return neg ? -(int64_t)q : (int64_t)q;
}

int64_t __moddi3(int64_t a, int64_t b) {
    int neg = (a < 0);
    uint64_t ua = (a < 0) ? (0ull - (uint64_t)a) : (uint64_t)a;
    uint64_t ub = (b < 0) ? (0ull - (uint64_t)b) : (uint64_t)b;
    uint64_t r = 0;
    __udivmoddi4(ua, ub, &r);
    return neg ? -(int64_t)r : (int64_t)r;
}

// ---- Exact Integer-Only IEEE-754 Single-Precision Soft-Float Builtins ----

static inline uint32_t f32_bits(float f) { uint32_t u; memcpy(&u, &f, 4); return u; }
static inline float bits_f32(uint32_t u) { float f; memcpy(&f, &u, 4); return f; }
static inline uint64_t f64_bits(double d) { uint64_t u; memcpy(&u, &d, 8); return u; }
static inline double bits_f64(uint64_t u) { double d; memcpy(&d, &u, 8); return d; }

static inline int clz32_soft(uint32_t x) {
    if (x == 0) return 32;
    int n = 0;
    if ((x & 0xFFFF0000u) == 0) { n += 16; x <<= 16; }
    if ((x & 0xFF000000u) == 0) { n += 8;  x <<= 8;  }
    if ((x & 0xF0000000u) == 0) { n += 4;  x <<= 4;  }
    if ((x & 0xC0000000u) == 0) { n += 2;  x <<= 2;  }
    if ((x & 0x80000000u) == 0) { n += 1; }
    return n;
}

static uint32_t pack_f32_rne(uint32_t sign, int32_t exp, uint32_t sig_g_r_s) {
    // sig_g_r_s has implicit 1 at bit 26 (23 frac bits + 3 G/R/S bits)
    if (sig_g_r_s == 0) return sign;
    int lz = clz32_soft(sig_g_r_s);
    // Bit 26 corresponds to lz == 5 (31 - 26 == 5)
    if (lz < 5) {
        int rsh = 5 - lz;
        uint32_t sticky = (sig_g_r_s & ((1u << rsh) - 1u)) ? 1u : 0u;
        sig_g_r_s = (sig_g_r_s >> rsh) | sticky;
        exp += rsh;
    } else if (lz > 5 && exp > 1) {
        int lsh = lz - 5;
        if (exp - lsh < 1) lsh = exp - 1;
        sig_g_r_s <<= lsh;
        exp -= lsh;
    }
    if (exp <= 0) {
        int shift = 1 - exp;
        if (shift >= 31) return sign;
        uint32_t rem = sig_g_r_s & ((1u << shift) - 1u);
        sig_g_r_s = (sig_g_r_s >> shift) | (rem ? 1u : 0u);
        exp = 0;
    }
    uint32_t grs = sig_g_r_s & 7u;
    uint32_t mant = sig_g_r_s >> 3;
    if (grs > 4u || (grs == 4u && (mant & 1u))) {
        mant++;
        if (mant >= (1u << 24)) {
            mant >>= 1;
            exp++;
        }
    }
    if (exp >= 255) return sign | 0x7F800000u;
    if (mant < (1u << 23)) exp = 0;
    return sign | ((uint32_t)exp << 23) | (mant & 0x7FFFFFu);
}

static uint32_t soft_addsub_f32(uint32_t ua, uint32_t ub, uint32_t flip_b) {
    ub ^= flip_b;
    uint32_t sa = ua & 0x80000000u, sb = ub & 0x80000000u;
    int32_t ea = (int32_t)((ua >> 23) & 0xFFu);
    int32_t eb = (int32_t)((ub >> 23) & 0xFFu);
    uint32_t ma = ua & 0x7FFFFFu, mb = ub & 0x7FFFFFu;

    if (ea == 255) return (ma || (eb == 255 && (mb || sa != sb))) ? 0x7FC00000u : ua;
    if (eb == 255) return ub;
    if (ea == 0 && ma == 0) return (eb == 0 && mb == 0) ? (sa & sb) : ub;
    if (eb == 0 && mb == 0) return ua;

    uint32_t siga = (ea ? (ma | 0x800000u) : ma) << 3;
    uint32_t sigb = (eb ? (mb | 0x800000u) : mb) << 3;
    if (ea == 0) ea = 1;
    if (eb == 0) eb = 1;

    if (ea < eb || (ea == eb && siga < sigb)) {
        uint32_t ts = sa; sa = sb; sb = ts;
        int32_t te = ea; ea = eb; eb = te;
        uint32_t tm = siga; siga = sigb; sigb = tm;
    }

    int32_t de = ea - eb;
    if (de > 0) {
        if (de >= 31) {
            sigb = sigb ? 1u : 0u;
        } else {
            uint32_t sticky = (sigb & ((1u << de) - 1u)) ? 1u : 0u;
            sigb = (sigb >> de) | sticky;
        }
    }

    uint32_t sig = (sa == sb) ? (siga + sigb) : (siga - sigb);
    if (sig == 0) return 0u;
    return pack_f32_rne(sa, ea, sig);
}

float __addsf3(float a, float b) { return bits_f32(soft_addsub_f32(f32_bits(a), f32_bits(b), 0u)); }
float __subsf3(float a, float b) { return bits_f32(soft_addsub_f32(f32_bits(a), f32_bits(b), 0x80000000u)); }

float __mulsf3(float a, float b) {
    uint32_t ua = f32_bits(a), ub = f32_bits(b);
    uint32_t s = (ua ^ ub) & 0x80000000u;
    int32_t ea = (int32_t)((ua >> 23) & 0xFFu), eb = (int32_t)((ub >> 23) & 0xFFu);
    uint32_t ma = ua & 0x7FFFFFu, mb = ub & 0x7FFFFFu;

    if (ea == 255) return bits_f32((ma || (eb == 0 && mb == 0)) ? 0x7FC00000u : (s | 0x7F800000u));
    if (eb == 255) return bits_f32((mb || (ea == 0 && ma == 0)) ? 0x7FC00000u : (s | 0x7F800000u));
    if ((ea == 0 && ma == 0) || (eb == 0 && mb == 0)) return bits_f32(s);

    if (ea == 0) { int sh = clz32_soft(ma) - 8; ma <<= sh; ea = 1 - sh; } else ma |= 0x800000u;
    if (eb == 0) { int sh = clz32_soft(mb) - 8; mb <<= sh; eb = 1 - sh; } else mb |= 0x800000u;

    int32_t exp = ea + eb - 127;
    uint64_t prod = (uint64_t)ma * (uint64_t)mb; // 48 bits, MSB at bit 46 or 47
    if (prod & (1ull << 47)) {
        uint32_t sticky = (prod & ((1ull << 21) - 1ull)) ? 1u : 0u;
        uint32_t sig = (uint32_t)(prod >> 21) | sticky;
        exp++;
        return bits_f32(pack_f32_rne(s, exp, sig));
    } else {
        uint32_t sticky = (prod & ((1ull << 20) - 1ull)) ? 1u : 0u;
        uint32_t sig = (uint32_t)(prod >> 20) | sticky;
        return bits_f32(pack_f32_rne(s, exp, sig));
    }
}

float __divsf3(float a, float b) {
    uint32_t ua = f32_bits(a), ub = f32_bits(b);
    uint32_t s = (ua ^ ub) & 0x80000000u;
    int32_t ea = (int32_t)((ua >> 23) & 0xFFu), eb = (int32_t)((ub >> 23) & 0xFFu);
    uint32_t ma = ua & 0x7FFFFFu, mb = ub & 0x7FFFFFu;

    if (ea == 255) return bits_f32((ma || eb == 255) ? 0x7FC00000u : (s | 0x7F800000u));
    if (eb == 255) return bits_f32(mb ? 0x7FC00000u : s);
    if (eb == 0 && mb == 0) return bits_f32((ea == 0 && ma == 0) ? 0x7FC00000u : (s | 0x7F800000u));
    if (ea == 0 && ma == 0) return bits_f32(s);

    if (ea == 0) { int sh = clz32_soft(ma) - 8; ma <<= sh; ea = 1 - sh; } else ma |= 0x800000u;
    if (eb == 0) { int sh = clz32_soft(mb) - 8; mb <<= sh; eb = 1 - sh; } else mb |= 0x800000u;

    int32_t exp = ea - eb + 127;
    uint64_t num = (uint64_t)ma << 26;
    uint64_t rem = 0;
    uint64_t q = __udivmoddi4(num, (uint64_t)mb, &rem);
    uint32_t sig = (uint32_t)q | (rem ? 1u : 0u);
    return bits_f32(pack_f32_rne(s, exp, sig));
}

static int cmp_f32_core(uint32_t ua, uint32_t ub, int nan_ret) {
    if (((ua & 0x7FFFFFFFu) > 0x7F800000u) || ((ub & 0x7FFFFFFFu) > 0x7F800000u)) return nan_ret;
    if (((ua | ub) & 0x7FFFFFFFu) == 0u) return 0; // +0 == -0
    int sa = (ua >> 31) & 1, sb = (ub >> 31) & 1;
    if (sa != sb) return sa ? -1 : 1;
    if (ua == ub) return 0;
    int lt = (ua < ub);
    return sa ? (lt ? 1 : -1) : (lt ? -1 : 1);
}

int __eqsf2(float a, float b) { return cmp_f32_core(f32_bits(a), f32_bits(b), 1); }
int __nesf2(float a, float b) { return cmp_f32_core(f32_bits(a), f32_bits(b), 1); }
int __ltsf2(float a, float b) { return cmp_f32_core(f32_bits(a), f32_bits(b), 1); }
int __lesf2(float a, float b) { return cmp_f32_core(f32_bits(a), f32_bits(b), 1); }
int __gtsf2(float a, float b) { return cmp_f32_core(f32_bits(a), f32_bits(b), -1); }
int __gesf2(float a, float b) { return cmp_f32_core(f32_bits(a), f32_bits(b), -1); }
int __unordsf2(float a, float b) {
    uint32_t ua = f32_bits(a), ub = f32_bits(b);
    return ((ua & 0x7FFFFFFFu) > 0x7F800000u) || ((ub & 0x7FFFFFFFu) > 0x7F800000u);
}

float __floatunsisf(uint32_t i) {
    if (i == 0) return bits_f32(0u);
    int lz = clz32_soft(i);
    int32_t exp = 127 + (31 - lz);
    uint32_t sig;
    if (31 - lz <= 26) {
        sig = i << (26 - (31 - lz));
    } else {
        int sh = (31 - lz) - 26;
        uint32_t sticky = (i & ((1u << sh) - 1u)) ? 1u : 0u;
        sig = (i >> sh) | sticky;
    }
    return bits_f32(pack_f32_rne(0u, exp, sig));
}

float __floatsisf(int32_t i) {
    if (i == 0) return bits_f32(0u);
    uint32_t sign = (i < 0) ? 0x80000000u : 0u;
    uint32_t mag = (i < 0) ? (0u - (uint32_t)i) : (uint32_t)i;
    uint32_t u = f32_bits(__floatunsisf(mag)) | sign;
    return bits_f32(u);
}

int32_t __fixsfsi(float a) {
    uint32_t u = f32_bits(a);
    uint32_t sign = u >> 31;
    int32_t exp = (int32_t)((u >> 23) & 0xFFu) - 127;
    if (exp < 0) return 0;
    if (exp >= 31) return sign ? (int32_t)0x80000000u : 0x7FFFFFFF;
    uint32_t m = (u & 0x7FFFFFu) | 0x800000u;
    uint32_t val = (exp >= 23) ? (m << (exp - 23)) : (m >> (23 - exp));
    return sign ? -(int32_t)val : (int32_t)val;
}

uint32_t __fixunssfsi(float a) {
    uint32_t u = f32_bits(a);
    if (u >> 31) return 0u;
    int32_t exp = (int32_t)((u >> 23) & 0xFFu) - 127;
    if (exp < 0) return 0u;
    if (exp >= 32) return 0xFFFFFFFFu;
    uint32_t m = (u & 0x7FFFFFu) | 0x800000u;
    return (exp >= 23) ? (m << (exp - 23)) : (m >> (23 - exp));
}

// Minimal f32 <-> f64 bridge so C varargs (`printf("%f", x)`) work seamlessly!
double __extendsfdf2(float a) {
    uint32_t u = f32_bits(a);
    uint64_t sign = (uint64_t)(u >> 31) << 63;
    uint32_t exp = (u >> 23) & 0xFFu;
    uint32_t mant = u & 0x7FFFFFu;
    if (exp == 0 && mant == 0) return bits_f64(sign);
    if (exp == 255) return bits_f64(sign | (0x7FFull << 52) | ((uint64_t)mant << 29));
    if (exp == 0) {
        int sh = clz32_soft(mant) - 8;
        mant = (mant << sh) & 0x7FFFFFu;
        uint64_t dexp = (uint64_t)(1023 - 126 - sh);
        return bits_f64(sign | (dexp << 52) | ((uint64_t)mant << 29));
    }
    uint64_t dexp = (uint64_t)(exp - 127 + 1023);
    return bits_f64(sign | (dexp << 52) | ((uint64_t)mant << 29));
}

float __truncdfsf2(double d) {
    uint64_t u = f64_bits(d);
    uint32_t sign = (uint32_t)(u >> 63) << 31;
    int32_t exp = (int32_t)((u >> 52) & 0x7FFull);
    uint64_t mant = u & 0x000FFFFFFFFFFFFFull;
    if (exp == 0 && mant == 0) return bits_f32(sign);
    if (exp == 2047) return bits_f32(sign | 0x7F800000u | (mant ? 0x400000u : 0u));
    int32_t fexp = exp - 1023 + 127;
    uint64_t m53 = mant | (1ull << 52);
    uint32_t sticky = (m53 & ((1ull << 26) - 1ull)) ? 1u : 0u;
    uint32_t sig = (uint32_t)(m53 >> 26) | sticky;
    return bits_f32(pack_f32_rne(sign, fexp, sig));
}

double __adddf3(double a, double b) { return __extendsfdf2(__addsf3(__truncdfsf2(a), __truncdfsf2(b))); }
double __subdf3(double a, double b) { return __extendsfdf2(__subsf3(__truncdfsf2(a), __truncdfsf2(b))); }
double __muldf3(double a, double b) { return __extendsfdf2(__mulsf3(__truncdfsf2(a), __truncdfsf2(b))); }
double __divdf3(double a, double b) { return __extendsfdf2(__divsf3(__truncdfsf2(a), __truncdfsf2(b))); }
double __floatsidf(int32_t i) { return __extendsfdf2(__floatsisf(i)); }
int32_t __fixdfsi(double d) { return __fixsfsi(__truncdfsf2(d)); }
int __ltdf2(double a, double b) { return __ltsf2(__truncdfsf2(a), __truncdfsf2(b)); }
int __ledf2(double a, double b) { return __lesf2(__truncdfsf2(a), __truncdfsf2(b)); }
int __gtdf2(double a, double b) { return __gtsf2(__truncdfsf2(a), __truncdfsf2(b)); }
int __gedf2(double a, double b) { return __gesf2(__truncdfsf2(a), __truncdfsf2(b)); }
int __eqdf2(double a, double b) { return __eqsf2(__truncdfsf2(a), __truncdfsf2(b)); }
int __nedf2(double a, double b) { return __nesf2(__truncdfsf2(a), __truncdfsf2(b)); }

// ---- Math Library (`sqrtf`, `expf`, `logf`, `powf`, `sinf`, `cosf`) ----

float fabsf(float x) { return bits_f32(f32_bits(x) & 0x7FFFFFFFu); }
double fabs(double x) { return __extendsfdf2(fabsf(__truncdfsf2(x))); }

float floorf(float x) {
    int32_t i = (int32_t)x;
    float fi = (float)i;
    return (fi > x) ? (fi - 1.0f) : fi;
}

float sqrtf(float x) {
    if (x <= 0.0f) return 0.0f;
    uint32_t u = f32_bits(x);
    u = 0x1FBD1DF5u + (u >> 1);
    float y = bits_f32(u);
    y = 0.5f * (y + x / y);
    y = 0.5f * (y + x / y);
    y = 0.5f * (y + x / y);
    y = 0.5f * (y + x / y);
    return y;
}

float expf(float x) {
    if (x < -87.0f) return 0.0f;
    if (x > 88.0f) x = 88.0f;
    // exp(x) = 2^k * exp(r), |r| <= ln(2)/2
    float kf = floorf(x * 1.44269504089f + 0.5f);
    int32_t k = (int32_t)kf;
    float r = x - kf * 0.69314718056f;
    float r2 = r * r;
    float p = 1.0f + r + r2 * (0.5f + r * (0.16666667f + r * (0.041666668f + r * (0.0083333338f + r * 0.0013888889f))));
    int32_t bexp = k + 127;
    if (bexp <= 0) return 0.0f;
    if (bexp >= 255) return bits_f32(0x7F800000u);
    float scale = bits_f32((uint32_t)bexp << 23);
    return p * scale;
}

float logf(float x) {
    if (x <= 0.0f) return bits_f32(0xFF800000u);
    uint32_t u = f32_bits(x);
    int32_t e = (int32_t)((u >> 23) & 0xFFu) - 127;
    float m = bits_f32((u & 0x7FFFFFu) | 0x3F800000u);
    if (m > 1.41421356f) { m *= 0.5f; e++; }
    float y = (m - 1.0f) / (m + 1.0f);
    float y2 = y * y;
    float s = y * (2.0f + y2 * (0.66666667f + y2 * (0.4f + y2 * (0.28571429f + y2 * 0.22222222f))));
    return (float)e * 0.69314718056f + s;
}

float powf(float base, float exp) {
    if (base <= 0.0f) return 0.0f;
    return expf(exp * logf(base));
}

static float reduce_pi(float x) {
    const float TWO_PI = 6.28318530718f;
    const float INV_TWO_PI = 0.15915494309f;
    float k = floorf(x * INV_TWO_PI + 0.5f);
    return x - k * TWO_PI;
}

float sinf(float x) {
    float r = reduce_pi(x);
    if (r > 1.57079632679f) r = 3.14159265359f - r;
    else if (r < -1.57079632679f) r = -3.14159265359f - r;
    float r2 = r * r;
    return r * (1.0f + r2 * (-0.16666667f + r2 * (0.0083333310f + r2 * (-0.00019840874f + r2 * 2.7525562e-06f))));
}

float cosf(float x) {
    return sinf(x + 1.57079632679f);
}

float tanhf(float x) {
    if (x > 10.0f) return 1.0f;
    if (x < -10.0f) return -1.0f;
    float e2 = expf(2.0f * x);
    return (e2 - 1.0f) / (e2 + 1.0f);
}

double sqrt(double x) { return __extendsfdf2(sqrtf(__truncdfsf2(x))); }
double exp(double x)  { return __extendsfdf2(expf(__truncdfsf2(x))); }
double sin(double x)  { return __extendsfdf2(sinf(__truncdfsf2(x))); }
double cos(double x)  { return __extendsfdf2(cosf(__truncdfsf2(x))); }
double pow(double b, double e) { return __extendsfdf2(powf(__truncdfsf2(b), __truncdfsf2(e))); }

float atof(const char *s) {
    while (*s == ' ' || *s == '\t') s++;
    float sign = 1.0f;
    if (*s == '-') { sign = -1.0f; s++; }
    else if (*s == '+') { s++; }
    float val = 0.0f;
    while (*s >= '0' && *s <= '9') {
        val = val * 10.0f + (float)(*s - '0');
        s++;
    }
    if (*s == '.') {
        s++;
        float scale = 0.1f;
        while (*s >= '0' && *s <= '9') {
            val += (float)(*s - '0') * scale;
            scale *= 0.1f;
            s++;
        }
    }
    return sign * val;
}

// ---- Standard `<stdio.h>` Implementation ----

static FILE g_stdin  = {0, 0, 0};
static FILE g_stdout = {1, 0, 0};
static FILE g_stderr = {2, 0, 0};
FILE *stdin  = &g_stdin;
FILE *stdout = &g_stdout;
FILE *stderr = &g_stderr;

FILE *fopen(const char *path, const char *mode) {
    int flags = O_RDONLY;
    if (mode && mode[0] == 'w') flags = O_WRONLY | O_CREAT | O_TRUNC;
    else if (mode && mode[0] == 'a') flags = O_WRONLY | O_CREAT | O_APPEND;
    int fd = open(path, flags, 0644);
    if (fd < 0) return NULL;
    FILE *f = (FILE *)malloc(sizeof(FILE));
    if (!f) { close(fd); return NULL; }
    f->fd = fd;
    f->eof = 0;
    f->err = 0;
    return f;
}

int fclose(FILE *stream) {
    if (!stream) return EOF;
    int fd = stream->fd;
    if (stream != stdin && stream != stdout && stream != stderr) {
        free(stream);
    }
    return (fd >= 3) ? close(fd) : 0;
}

size_t fread(void *ptr, size_t size, size_t nmemb, FILE *stream) {
    if (!stream || size == 0 || nmemb == 0) return 0;
    size_t want = size * nmemb;
    uint8_t *dst = (uint8_t *)ptr;
    size_t got = 0;
    while (got < want) {
        ssize_t n = read(stream->fd, dst + got, want - got);
        if (n < 0) { stream->err = 1; break; }
        if (n == 0) { stream->eof = 1; break; }
        got += (size_t)n;
    }
    return got / size;
}

size_t fwrite(const void *ptr, size_t size, size_t nmemb, FILE *stream) {
    if (!stream || size == 0 || nmemb == 0) return 0;
    size_t want = size * nmemb;
    const uint8_t *src = (const uint8_t *)ptr;
    size_t done = 0;
    while (done < want) {
        ssize_t n = write(stream->fd, src + done, want - done);
        if (n <= 0) { stream->err = 1; break; }
        done += (size_t)n;
    }
    return done / size;
}

int fseek(FILE *stream, long offset, int whence) {
    if (!stream) return -1;
    off_t r = lseek(stream->fd, (off_t)offset, whence);
    return (r < 0) ? -1 : 0;
}

long ftell(FILE *stream) {
    if (!stream) return -1;
    return (long)lseek(stream->fd, 0, SEEK_CUR);
}

int fflush(FILE *stream) { (void)stream; return 0; }

int putchar(int c) {
    unsigned char ch = (unsigned char)c;
    return (write(1, &ch, 1) == 1) ? (int)ch : EOF;
}

int fputs(const char *s, FILE *stream) {
    size_t len = strlen(s);
    return (fwrite(s, 1, len, stream) == len) ? 0 : EOF;
}

int puts(const char *s) {
    if (fputs(s, stdout) == EOF) return EOF;
    return putchar('\n');
}

static void fmt_emit(char *buf, size_t size, size_t *pos, char c) {
    if (*pos + 1 < size) buf[*pos] = c;
    (*pos)++;
}

static void fmt_uint64(char *buf, size_t size, size_t *pos, uint64_t v, unsigned base, int upper, int width, char padc) {
    char tmp[32];
    int len = 0;
    const char *digits = upper ? "0123456789ABCDEF" : "0123456789abcdef";
    if (v == 0) {
        tmp[len++] = '0';
    } else {
        while (v > 0) {
            uint64_t rem = 0;
            v = __udivmoddi4(v, base, &rem);
            tmp[len++] = digits[rem];
        }
    }
    while (len < width) {
        fmt_emit(buf, size, pos, padc);
        width--;
    }
    while (len > 0) fmt_emit(buf, size, pos, tmp[--len]);
}

int vsnprintf(char *str, size_t size, const char *format, va_list ap) {
    size_t pos = 0;
    const char *p = format;
    while (*p) {
        if (*p != '%') {
            fmt_emit(str, size, &pos, *p++);
            continue;
        }
        p++;
        if (*p == '%') { fmt_emit(str, size, &pos, *p++); continue; }

        char padc = ' ';
        if (*p == '0') { padc = '0'; p++; }
        int width = 0;
        while (*p >= '0' && *p <= '9') { width = width * 10 + (*p - '0'); p++; }
        int prec = -1;
        if (*p == '.') {
            p++;
            prec = 0;
            while (*p >= '0' && *p <= '9') { prec = prec * 10 + (*p - '0'); p++; }
        }
        int is_long = 0;
        while (*p == 'l' || *p == 'z') { is_long++; p++; }

        char spec = *p ? *p++ : '\0';
        if (spec == 's') {
            const char *s = va_arg(ap, const char *);
            if (!s) s = "(null)";
            int limit = (prec >= 0) ? prec : 0x7FFFFFFF;
            while (*s && limit-- > 0) fmt_emit(str, size, &pos, *s++);
        } else if (spec == 'c') {
            char c = (char)va_arg(ap, int);
            fmt_emit(str, size, &pos, c);
        } else if (spec == 'd' || spec == 'i') {
            int64_t v = (is_long >= 2) ? va_arg(ap, int64_t) : (int64_t)va_arg(ap, int);
            if (v < 0) {
                fmt_emit(str, size, &pos, '-');
                if (width > 0) width--;
                fmt_uint64(str, size, &pos, 0ull - (uint64_t)v, 10u, 0, width, padc);
            } else {
                fmt_uint64(str, size, &pos, (uint64_t)v, 10u, 0, width, padc);
            }
        } else if (spec == 'u') {
            uint64_t v = (is_long >= 2) ? va_arg(ap, uint64_t) : (uint64_t)va_arg(ap, unsigned int);
            fmt_uint64(str, size, &pos, v, 10u, 0, width, padc);
        } else if (spec == 'x' || spec == 'X' || spec == 'p') {
            if (spec == 'p') { fmt_emit(str, size, &pos, '0'); fmt_emit(str, size, &pos, 'x'); }
            uint64_t v = (is_long >= 2) ? va_arg(ap, uint64_t) : (uint64_t)va_arg(ap, unsigned int);
            fmt_uint64(str, size, &pos, v, 16u, (spec == 'X'), width, padc);
        } else if (spec == 'f' || spec == 'g') {
            float fv = __truncdfsf2(va_arg(ap, double));
            if (fv < 0.0f) { fmt_emit(str, size, &pos, '-'); fv = -fv; }
            int decimals = (prec >= 0) ? prec : 4;
            int32_t ipart = (int32_t)fv;
            float rem = fv - (float)ipart;
            fmt_uint64(str, size, &pos, (uint64_t)(uint32_t)ipart, 10u, 0, 0, ' ');
            if (decimals > 0) {
                fmt_emit(str, size, &pos, '.');
                for (int d = 0; d < decimals; ++d) {
                    rem *= 10.0f;
                    int dig = (int)rem;
                    if (dig < 0) dig = 0;
                    if (dig > 9) dig = 9;
                    fmt_emit(str, size, &pos, (char)('0' + dig));
                    rem -= (float)dig;
                }
            }
        }
    }
    if (size > 0) {
        str[(pos < size) ? pos : (size - 1)] = '\0';
    }
    return (int)pos;
}

int snprintf(char *str, size_t size, const char *format, ...) {
    va_list ap;
    va_start(ap, format);
    int r = vsnprintf(str, size, format, ap);
    va_end(ap);
    return r;
}

int sprintf(char *str, const char *format, ...) {
    va_list ap;
    va_start(ap, format);
    int r = vsnprintf(str, 65536u, format, ap);
    va_end(ap);
    return r;
}

int fprintf(FILE *stream, const char *format, ...) {
    char buf[1024];
    va_list ap;
    va_start(ap, format);
    int n = vsnprintf(buf, sizeof(buf), format, ap);
    va_end(ap);
    size_t len = (n < 0) ? 0u : (((size_t)n < sizeof(buf)) ? (size_t)n : (sizeof(buf) - 1u));
    if (len > 0 && stream) fwrite(buf, 1, len, stream);
    return n;
}

int printf(const char *format, ...) {
    char buf[1024];
    va_list ap;
    va_start(ap, format);
    int n = vsnprintf(buf, sizeof(buf), format, ap);
    va_end(ap);
    size_t len = (n < 0) ? 0u : (((size_t)n < sizeof(buf)) ? (size_t)n : (sizeof(buf) - 1u));
    if (len > 0) write(1, buf, len);
    return n;
}
