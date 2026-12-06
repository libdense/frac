#ifndef _FRAC_RV32_CTYPE_H
#define _FRAC_RV32_CTYPE_H
static inline int isprint(int c) { return (c >= 0x20 && c <= 0x7e); }
static inline int isspace(int c) { return (c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v'); }
static inline int isdigit(int c) { return (c >= '0' && c <= '9'); }
#endif
