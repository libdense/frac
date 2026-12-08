/* SPDX-License-Identifier: MIT OR GPL-2.0-only */
/*
 * frac_n4_slab.h — Portable C11/C++17 Pure-Softspace N4 Full-H32 Dual-Slab
 *                  Codec, Inline MAC32, N3a 0-Byte Provenance Trits,
 *                  N2 Sparse Involutory XOR Overlays, and Reversible XOR History.
 *
 * Key invariants:
 *   - FracParticle16 (16-byte aligned): c0, c1, c2 carry 56 payload bits +
 *     N3a provenance trit (sec[3:2]) inside finite IEEE-754 float32 words in
 *     [0.5, 1.0) (`0x3F000000 | payload`); c3 carries inline MAC32(c0,c1,c2,gidx).
 *   - N4 Full-H32 (FWHT32 + 6-bit coarse outer + 6-bit residual inner):
 *     32 float32s (128 B) -> 4 outer particles (64 B, 1.00x Scout bandwidth)
 *     + 4 inner particles (64 B, 2.00x Master bandwidth) = 128 B = 1.00x total RAM.
 *   - N2 Bitwise XOR overlays & history: involutory (A ^ B ^ B == A), zero float
 *     drift (`restore_abs_err == 0.0`) for arbitrary non-dyadic deltas.
 */

#ifndef FRAC_N4_SLAB_H
#define FRAC_N4_SLAB_H

#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FRAC_N4_BLOCK               32u
#define FRAC_N4_PARTICLES_PER_BLOCK 4u

/* N3a 0-byte provenance trits encoded in particle sec[3:2] */
#define FRAC_N3A_PROV_BASE          0u
#define FRAC_N3A_PROV_PROPOSED      1u
#define FRAC_N3A_PROV_VERIFIED      2u

#if defined(__cplusplus)
struct alignas(16) FracParticle16 {
    uint32_t c0;
    uint32_t c1;
    uint32_t c2;
    uint32_t c3;
};
static_assert(sizeof(FracParticle16) == 16u, "FracParticle16 must be 16 bytes");
static_assert(alignof(FracParticle16) == 16u, "FracParticle16 must be 16-byte aligned");
#else
typedef struct FracParticle16 {
    _Alignas(16) uint32_t c0;
    uint32_t c1;
    uint32_t c2;
    uint32_t c3;
} FracParticle16;
_Static_assert(sizeof(FracParticle16) == 16u, "FracParticle16 must be 16 bytes");
_Static_assert(_Alignof(FracParticle16) == 16u, "FracParticle16 must be 16-byte aligned");
#endif

typedef struct FracN4Slab {
    size_t          n_blocks;
    FracParticle16 *outer;
    FracParticle16 *inner;
    uint8_t        *prov;
    uint32_t        epoch;
} FracN4Slab;

typedef struct FracXorOverlay {
    uint32_t        n_touched;
    uint32_t       *blk;
    FracParticle16 *xo;
    FracParticle16 *xi;
} FracXorOverlay;

typedef struct FracXorDelta {
    size_t          n_blocks;
    FracParticle16 *xo;
    FracParticle16 *xi;
    uint8_t        *prev_prov;
    uint32_t        prev_epoch;
} FracXorDelta;

typedef struct FracXorHistory {
    FracXorDelta *d;
    size_t        n;
    size_t        cap;
    size_t        bytes;
} FracXorHistory;

/* ---- Portable low-level bit & float32 helpers ---- */

static inline uint32_t frac_n4_rotl32(uint32_t x, uint32_t r) {
    return (x << r) | (x >> (32u - r));
}

static inline uint32_t frac_n4_f32_to_u32(float f) {
    uint32_t u = 0u;
    memcpy(&u, &f, sizeof(u));
    return u;
}

static inline float frac_n4_u32_to_f32(uint32_t u) {
    float f = 0.0f;
    memcpy(&f, &u, sizeof(f));
    return f;
}

static inline int frac_n4_clampi(int v, int lo, int hi) {
    return (v < lo) ? lo : ((v > hi) ? hi : v);
}

static inline void *frac_n4_zalloc(size_t bytes) {
    size_t sz = (bytes == 0u) ? 16u : ((bytes + 15u) & ~(size_t)15u);
    return calloc(1u, sz);
}

/* Involutory bitwise XOR float32 scalar helpers (zero drift for arbitrary deltas) */
static inline uint32_t frac_f32_xor_mask(float base_f32, float eff_f32) {
    return frac_n4_f32_to_u32(base_f32) ^ frac_n4_f32_to_u32(eff_f32);
}

static inline float frac_f32_xor_apply(float v_f32, uint32_t xor_mask) {
    return frac_n4_u32_to_f32(frac_n4_f32_to_u32(v_f32) ^ xor_mask);
}

/* ---- Inline MAC32 & IEEE-754 [0.5, 1.0) Particle16 + N3a Provenance Codec ---- */

static inline uint32_t frac_n4_mac32(uint32_t c0, uint32_t c1, uint32_t c2, uint32_t gidx) {
    uint32_t h = c0 ^ frac_n4_rotl32(c1, 11u) ^ frac_n4_rotl32(c2, 23u) ^ (gidx * 0x9E3779B9u);
    h ^= h >> 16u;
    h *= 0x85EBCA6Bu;
    h ^= h >> 13u;
    h *= 0xC2B2AE35u;
    h ^= h >> 16u;
    return h;
}

static inline FracParticle16 frac_n4_enc_particle56(uint64_t bits56, uint32_t trit, uint32_t gidx) {
    uint32_t lo32 = (uint32_t)(bits56 & 0xFFFFFFFFull) ^ (gidx * 2654435761u + 0x9E3779B9u);
    uint32_t hi24 = (uint32_t)((bits56 >> 32u) & 0xFFFFFFull)
                  ^ ((gidx * 2246822519u + 0x85EBCA6Bu) & 0xFFFFFFu);
    uint32_t sec  = (uint32_t)(((bits56 >> 54u) & 0x3ull) | ((trit % 3u) << 2u));
    FracParticle16 p;
    p.c0 = 0x3F000000u | (lo32 & 0x007FFFFFu);
    p.c1 = 0x3F000000u | (((lo32 >> 23u) | ((hi24 & 0x3FFFu) << 9u)) & 0x007FFFFFu);
    p.c2 = 0x3F000000u | (((hi24 >> 14u) | (sec << 10u)) & 0x007FFFFFu);
    p.c3 = frac_n4_mac32(p.c0, p.c1, p.c2, gidx);
    return p;
}

static inline uint64_t frac_n4_dec_particle56(FracParticle16 p, uint32_t gidx,
                                              uint32_t *trit_out, uint32_t *mac_ok_out) {
    uint32_t m0, m1, m2, lo32, hi24;
    if (mac_ok_out) {
        *mac_ok_out = (p.c3 == frac_n4_mac32(p.c0, p.c1, p.c2, gidx)) ? 1u : 0u;
    }
    m0 = p.c0 & 0x007FFFFFu;
    m1 = p.c1 & 0x007FFFFFu;
    m2 = p.c2 & 0x007FFFFFu;
    lo32 = (m0 | ((m1 & 0x1FFu) << 23u)) ^ (gidx * 2654435761u + 0x9E3779B9u);
    hi24 = ((((m1 >> 9u) & 0x3FFFu) | ((m2 & 0x3FFu) << 14u))
            ^ ((gidx * 2246822519u + 0x85EBCA6Bu) & 0xFFFFFFu)) & 0xFFFFFFu;
    if (trit_out) {
        *trit_out = ((m2 >> 10u) >> 2u) % 3u;
    }
    return ((uint64_t)lo32) | (((uint64_t)hi24) << 32u);
}

static inline int frac_n4_verify_particle_mac(FracParticle16 p, uint32_t gidx) {
    return (p.c3 == frac_n4_mac32(p.c0, p.c1, p.c2, gidx)) ? 1 : 0;
}

/* ---- FWHT32 & N4 Full-H32 Dual-Slab Block Codec ---- */

static inline uint32_t frac_n4_sign_mask32(uint32_t blk) {
    uint32_t x = (blk * 0x9E3779B9u) ^ 0xA5A5A5A5u;
    x ^= x >> 16u;
    x *= 0x85EBCA6Bu;
    x ^= x >> 13u;
    x *= 0xC2B2AE35u;
    x ^= x >> 16u;
    return x;
}

static inline void frac_fwht32(float v[32]) {
    const float inv_s = 0.17677669529663688f; /* 1 / sqrt(32) */
    int len, i, j;
    for (len = 1; len < 32; len <<= 1) {
        for (i = 0; i < 32; i += (len << 1)) {
            for (j = 0; j < len; ++j) {
                float a = v[i + j];
                float b = v[i + j + len];
                v[i + j]       = a + b;
                v[i + j + len] = a - b;
            }
        }
    }
    for (i = 0; i < 32; ++i) {
        v[i] *= inv_s;
    }
}

static inline void frac_n4_pack_q32(const int q[32], uint32_t scale_bits, uint64_t b[4]) {
    int i;
    b[0] = ((uint64_t)(scale_bits & 3u)) << 54u;
    b[1] = ((uint64_t)((scale_bits >> 2u) & 3u)) << 54u;
    b[2] = ((uint64_t)((scale_bits >> 4u) & 3u)) << 54u;
    b[3] = ((uint64_t)((scale_bits >> 6u) & 0x3FFFFFFu)) << 30u;
    for (i = 0; i < 9; ++i) b[0] |= ((uint64_t)(uint32_t)(q[i] + 32)) << (6 * i);
    for (i = 0; i < 9; ++i) b[1] |= ((uint64_t)(uint32_t)(q[9 + i] + 32)) << (6 * i);
    for (i = 0; i < 9; ++i) b[2] |= ((uint64_t)(uint32_t)(q[18 + i] + 32)) << (6 * i);
    for (i = 0; i < 5; ++i) b[3] |= ((uint64_t)(uint32_t)(q[27 + i] + 32)) << (6 * i);
}

static inline void frac_n4_unpack_add_q32(const uint64_t b[4], float v[32]) {
    uint32_t sb = (uint32_t)((b[0] >> 54u) & 3u)
                | ((uint32_t)((b[1] >> 54u) & 3u) << 2u)
                | ((uint32_t)((b[2] >> 54u) & 3u) << 4u)
                | ((uint32_t)((b[3] >> 30u) & 0x3FFFFFFu) << 6u);
    float d = frac_n4_u32_to_f32(sb);
    int i;
    for (i = 0; i < 9; ++i) v[i]      += (float)((int)((b[0] >> (6 * i)) & 63u) - 32) * d;
    for (i = 0; i < 9; ++i) v[9 + i]  += (float)((int)((b[1] >> (6 * i)) & 63u) - 32) * d;
    for (i = 0; i < 9; ++i) v[18 + i] += (float)((int)((b[2] >> (6 * i)) & 63u) - 32) * d;
    for (i = 0; i < 5; ++i) v[27 + i] += (float)((int)((b[3] >> (6 * i)) & 63u) - 32) * d;
}

static inline void frac_n4_seal_block(const float w32[32], uint32_t blk,
                                      uint32_t prov, uint32_t epoch,
                                      FracParticle16 po[4], FracParticle16 pi[4]) {
    uint32_t smask = frac_n4_sign_mask32(blk);
    float v[32];
    float resid[32];
    int q1[32], q2[32];
    float vmax = 0.0f, rmax = 0.0f;
    float d1, inv_d1, d2, inv_d2;
    uint64_t b[4], rb[4];
    uint32_t e, tr_o[4], gp;
    int i, k;

    for (i = 0; i < 32; ++i) {
        v[i] = w32[i] * (((smask >> (uint32_t)i) & 1u) ? -1.0f : 1.0f);
    }
    frac_fwht32(v);

    for (i = 0; i < 32; ++i) {
        float av = fabsf(v[i]);
        if (av > vmax) vmax = av;
    }
    d1 = vmax / 31.0f;
    inv_d1 = (d1 > 1e-30f) ? (1.0f / d1) : 0.0f;
    for (i = 0; i < 32; ++i) {
        q1[i] = frac_n4_clampi((int)rintf(v[i] * inv_d1), -31, 31);
        resid[i] = v[i] - (float)q1[i] * d1;
        {
            float ar = fabsf(resid[i]);
            if (ar > rmax) rmax = ar;
        }
    }
    d2 = rmax / 31.0f;
    inv_d2 = (d2 > 1e-30f) ? (1.0f / d2) : 0.0f;
    for (i = 0; i < 32; ++i) {
        q2[i] = frac_n4_clampi((int)rintf(resid[i] * inv_d2), -31, 31);
    }

    frac_n4_pack_q32(q1, frac_n4_f32_to_u32(d1), b);
    frac_n4_pack_q32(q2, frac_n4_f32_to_u32(d2), rb);

    e = epoch % 27u;
    tr_o[0] = prov % 3u;
    tr_o[1] = e % 3u;
    tr_o[2] = (e / 3u) % 3u;
    tr_o[3] = (e / 9u) % 3u;
    gp = blk * FRAC_N4_PARTICLES_PER_BLOCK;
    for (k = 0; k < 4; ++k) {
        po[k] = frac_n4_enc_particle56(b[k], tr_o[k], gp + (uint32_t)k);
        pi[k] = frac_n4_enc_particle56(rb[k], prov % 3u, gp + (uint32_t)k);
    }
}

/*
 * Decodes 1 N4 block (32 float32s). Pass `pi = NULL` for 1.00x Scout outer decode,
 * or non-NULL `pi` for 2.00x Master dual-slab decode.
 * Returns number of inline MAC32 verification failures (0 == clean).
 */
static inline uint32_t frac_n4_decode_block(const FracParticle16 po[4],
                                            const FracParticle16 *pi,
                                            uint32_t blk,
                                            float out32[32],
                                            uint32_t *prov_out) {
    uint32_t gp = blk * FRAC_N4_PARTICLES_PER_BLOCK;
    uint32_t bad = 0u, tr = 0u, ok = 0u;
    uint64_t b[4];
    float v[32];
    uint32_t smask;
    int i, k;

    for (k = 0; k < 4; ++k) {
        b[k] = frac_n4_dec_particle56(po[k], gp + (uint32_t)k, (k == 0) ? &tr : NULL, &ok);
        if (!ok) bad++;
    }
    if (prov_out) *prov_out = tr;

    memset(v, 0, sizeof(v));
    frac_n4_unpack_add_q32(b, v);
    if (pi) {
        uint64_t rb[4];
        for (k = 0; k < 4; ++k) {
            rb[k] = frac_n4_dec_particle56(pi[k], gp + (uint32_t)k, NULL, &ok);
            if (!ok) bad++;
        }
        frac_n4_unpack_add_q32(rb, v);
    }

    frac_fwht32(v);
    smask = frac_n4_sign_mask32(blk);
    for (i = 0; i < 32; ++i) {
        out32[i] = v[i] * (((smask >> (uint32_t)i) & 1u) ? -1.0f : 1.0f);
    }
    return bad;
}

/* ---- FracN4Slab Lifecycle & Bulk Operations ---- */

static inline int frac_n4_slab_alloc(FracN4Slab *s, size_t n_blocks) {
    if (!s || n_blocks == 0u) return -1;
    memset(s, 0, sizeof(*s));
    s->n_blocks = n_blocks;
    s->outer = (FracParticle16 *)frac_n4_zalloc(n_blocks * FRAC_N4_PARTICLES_PER_BLOCK * sizeof(FracParticle16));
    s->inner = (FracParticle16 *)frac_n4_zalloc(n_blocks * FRAC_N4_PARTICLES_PER_BLOCK * sizeof(FracParticle16));
    s->prov  = (uint8_t *)frac_n4_zalloc(n_blocks);
    if (!s->outer || !s->inner || !s->prov) {
        free(s->outer);
        free(s->inner);
        free(s->prov);
        memset(s, 0, sizeof(*s));
        return -1;
    }
    s->epoch = 0u;
    return 0;
}

static inline void frac_n4_slab_free(FracN4Slab *s) {
    if (!s) return;
    free(s->outer);
    free(s->inner);
    free(s->prov);
    memset(s, 0, sizeof(*s));
}

static inline void frac_n4_slab_copy(FracN4Slab *dst, const FracN4Slab *src) {
    size_t pt_bytes = src->n_blocks * FRAC_N4_PARTICLES_PER_BLOCK * sizeof(FracParticle16);
    memcpy(dst->outer, src->outer, pt_bytes);
    memcpy(dst->inner, src->inner, pt_bytes);
    memcpy(dst->prov, src->prov, src->n_blocks);
    dst->epoch = src->epoch;
}

static inline int frac_n4_slab_equal(const FracN4Slab *a, const FracN4Slab *b) {
    size_t pt_bytes;
    if (!a || !b || a->n_blocks != b->n_blocks) return 0;
    pt_bytes = a->n_blocks * FRAC_N4_PARTICLES_PER_BLOCK * sizeof(FracParticle16);
    return (memcmp(a->outer, b->outer, pt_bytes) == 0 &&
            memcmp(a->inner, b->inner, pt_bytes) == 0) ? 1 : 0;
}

static inline uint32_t frac_n4_slab_seal_all(FracN4Slab *s, const float *w,
                                             uint32_t prov, uint32_t epoch) {
    uint32_t bad = 0u;
    size_t blk;
    s->epoch = epoch;
    for (blk = 0u; blk < s->n_blocks; ++blk) {
        float chk[32];
        frac_n4_seal_block(w + blk * FRAC_N4_BLOCK, (uint32_t)blk, prov, epoch,
                           &s->outer[blk * FRAC_N4_PARTICLES_PER_BLOCK],
                           &s->inner[blk * FRAC_N4_PARTICLES_PER_BLOCK]);
        s->prov[blk] = (uint8_t)(prov % 3u);
        bad += frac_n4_decode_block(&s->outer[blk * FRAC_N4_PARTICLES_PER_BLOCK],
                                    &s->inner[blk * FRAC_N4_PARTICLES_PER_BLOCK],
                                    (uint32_t)blk, chk, NULL);
    }
    return bad;
}

static inline uint32_t frac_n4_slab_decode_all(const FracN4Slab *s, float *w, int use_inner) {
    uint32_t bad = 0u;
    size_t blk;
    for (blk = 0u; blk < s->n_blocks; ++blk) {
        bad += frac_n4_decode_block(&s->outer[blk * FRAC_N4_PARTICLES_PER_BLOCK],
                                    use_inner ? &s->inner[blk * FRAC_N4_PARTICLES_PER_BLOCK] : NULL,
                                    (uint32_t)blk, w + blk * FRAC_N4_BLOCK, NULL);
    }
    return bad;
}

static inline void frac_n4_xor_into(FracParticle16 *dst, const FracParticle16 *x, size_t n) {
    size_t i;
    for (i = 0u; i < n; ++i) {
        dst[i].c0 ^= x[i].c0;
        dst[i].c1 ^= x[i].c1;
        dst[i].c2 ^= x[i].c2;
        dst[i].c3 ^= x[i].c3;
    }
}

/* ---- N2 Sparse Bitwise XOR Overlays ---- */

static inline void frac_n4_ov_free(FracXorOverlay *ov) {
    if (!ov) return;
    free(ov->blk);
    free(ov->xo);
    free(ov->xi);
    memset(ov, 0, sizeof(*ov));
}

static inline size_t frac_n4_ov_bytes(const FracXorOverlay *ov) {
    if (!ov) return 0u;
    return (size_t)ov->n_touched * (sizeof(uint32_t) + 8u * sizeof(FracParticle16));
}

static inline uint32_t frac_n4_ov_build(FracXorOverlay *ov, const FracN4Slab *base,
                                        const float *w_target, const uint8_t *touched,
                                        uint32_t prov, uint32_t epoch) {
    uint32_t n = 0u, j = 0u, t, bad = 0u;
    size_t b;
    memset(ov, 0, sizeof(*ov));
    for (b = 0u; b < base->n_blocks; ++b) {
        if (touched[b]) n++;
    }
    ov->n_touched = n;
    ov->blk = (uint32_t *)frac_n4_zalloc((size_t)(n ? n : 1u) * sizeof(uint32_t));
    ov->xo  = (FracParticle16 *)frac_n4_zalloc((size_t)(n ? n : 1u) * FRAC_N4_PARTICLES_PER_BLOCK * sizeof(FracParticle16));
    ov->xi  = (FracParticle16 *)frac_n4_zalloc((size_t)(n ? n : 1u) * FRAC_N4_PARTICLES_PER_BLOCK * sizeof(FracParticle16));
    if (!ov->blk || !ov->xo || !ov->xi) {
        frac_n4_ov_free(ov);
        return 1u;
    }
    for (b = 0u; b < base->n_blocks; ++b) {
        if (touched[b]) ov->blk[j++] = (uint32_t)b;
    }
    for (t = 0u; t < n; ++t) {
        uint32_t blk = ov->blk[t];
        FracParticle16 po[4], pi[4];
        float chk[32];
        int k;
        frac_n4_seal_block(w_target + (size_t)blk * FRAC_N4_BLOCK, blk, prov, epoch, po, pi);
        bad += frac_n4_decode_block(po, pi, blk, chk, NULL);
        for (k = 0; k < 4; ++k) {
            const FracParticle16 *bo = &base->outer[(size_t)blk * 4u + (size_t)k];
            const FracParticle16 *bi = &base->inner[(size_t)blk * 4u + (size_t)k];
            FracParticle16 *xo = &ov->xo[(size_t)t * 4u + (size_t)k];
            FracParticle16 *xi = &ov->xi[(size_t)t * 4u + (size_t)k];
            xo->c0 = bo->c0 ^ po[k].c0;
            xo->c1 = bo->c1 ^ po[k].c1;
            xo->c2 = bo->c2 ^ po[k].c2;
            xo->c3 = bo->c3 ^ po[k].c3;
            xi->c0 = bi->c0 ^ pi[k].c0;
            xi->c1 = bi->c1 ^ pi[k].c1;
            xi->c2 = bi->c2 ^ pi[k].c2;
            xi->c3 = bi->c3 ^ pi[k].c3;
        }
    }
    return bad;
}

static inline void frac_n4_ov_toggle(FracN4Slab *s, const FracXorOverlay *ov) {
    uint32_t t;
    for (t = 0u; t < ov->n_touched; ++t) {
        size_t blk = (size_t)ov->blk[t];
        frac_n4_xor_into(&s->outer[blk * 4u], &ov->xo[(size_t)t * 4u], 4u);
        frac_n4_xor_into(&s->inner[blk * 4u], &ov->xi[(size_t)t * 4u], 4u);
    }
}

/* ---- Reversible XOR Commit History & Bit-Exact Unfold ---- */

static inline void frac_n4_hist_init(FracXorHistory *h) {
    if (h) memset(h, 0, sizeof(*h));
}

static inline void frac_n4_hist_free(FracXorHistory *h) {
    size_t i;
    if (!h) return;
    for (i = 0u; i < h->n; ++i) {
        free(h->d[i].xo);
        free(h->d[i].xi);
        free(h->d[i].prev_prov);
    }
    free(h->d);
    memset(h, 0, sizeof(*h));
}

static inline int frac_n4_hist_push(FracXorHistory *h, size_t n_blocks,
                                    FracParticle16 *xo, FracParticle16 *xi,
                                    uint8_t *prev_prov, uint32_t prev_epoch) {
    size_t np = n_blocks * FRAC_N4_PARTICLES_PER_BLOCK;
    if (h->n == h->cap) {
        size_t nc = h->cap ? (h->cap * 2u) : 16u;
        FracXorDelta *nd = (FracXorDelta *)realloc(h->d, nc * sizeof(FracXorDelta));
        if (!nd) return -1;
        h->d = nd;
        h->cap = nc;
    }
    h->d[h->n].n_blocks   = n_blocks;
    h->d[h->n].xo         = xo;
    h->d[h->n].xi         = xi;
    h->d[h->n].prev_prov  = prev_prov;
    h->d[h->n].prev_epoch = prev_epoch;
    h->n++;
    h->bytes += 2u * np * sizeof(FracParticle16) + n_blocks;
    return 0;
}

static inline int frac_n4_slab_install(FracN4Slab *cur, const FracN4Slab *stg, FracXorHistory *h) {
    size_t np, i;
    FracParticle16 *xo, *xi;
    uint8_t *prev_prov = NULL;
    uint32_t prev_epoch;

    if (!cur || !stg || cur->n_blocks != stg->n_blocks) return -1;
    np = cur->n_blocks * FRAC_N4_PARTICLES_PER_BLOCK;
    xo = (FracParticle16 *)frac_n4_zalloc(np * sizeof(FracParticle16));
    xi = (FracParticle16 *)frac_n4_zalloc(np * sizeof(FracParticle16));
    if (h) prev_prov = (uint8_t *)frac_n4_zalloc(cur->n_blocks);
    if (!xo || !xi || (h && !prev_prov)) {
        free(xo);
        free(xi);
        free(prev_prov);
        return -1;
    }

    for (i = 0u; i < np; ++i) {
        xo[i].c0 = cur->outer[i].c0 ^ stg->outer[i].c0;
        xo[i].c1 = cur->outer[i].c1 ^ stg->outer[i].c1;
        xo[i].c2 = cur->outer[i].c2 ^ stg->outer[i].c2;
        xo[i].c3 = cur->outer[i].c3 ^ stg->outer[i].c3;
        xi[i].c0 = cur->inner[i].c0 ^ stg->inner[i].c0;
        xi[i].c1 = cur->inner[i].c1 ^ stg->inner[i].c1;
        xi[i].c2 = cur->inner[i].c2 ^ stg->inner[i].c2;
        xi[i].c3 = cur->inner[i].c3 ^ stg->inner[i].c3;
    }
    prev_epoch = cur->epoch;
    if (prev_prov) memcpy(prev_prov, cur->prov, cur->n_blocks);

    frac_n4_xor_into(cur->outer, xo, np);
    frac_n4_xor_into(cur->inner, xi, np);
    memcpy(cur->prov, stg->prov, cur->n_blocks);
    cur->epoch = stg->epoch;

    if (h) {
        if (frac_n4_hist_push(h, cur->n_blocks, xo, xi, prev_prov, prev_epoch) != 0) {
            /* Roll back to keep history & slab consistent on OOM */
            frac_n4_xor_into(cur->outer, xo, np);
            frac_n4_xor_into(cur->inner, xi, np);
            memcpy(cur->prov, prev_prov, cur->n_blocks);
            cur->epoch = prev_epoch;
            free(xo);
            free(xi);
            free(prev_prov);
            return -1;
        }
    } else {
        free(xo);
        free(xi);
    }
    return 0;
}

static inline int frac_n4_hist_unfold_one(FracN4Slab *cur, FracXorHistory *h) {
    FracXorDelta *top;
    size_t np;
    if (!cur || !h || h->n == 0u) return -1;
    top = &h->d[h->n - 1u];
    if (top->n_blocks != cur->n_blocks) return -1;
    np = cur->n_blocks * FRAC_N4_PARTICLES_PER_BLOCK;
    frac_n4_xor_into(cur->outer, top->xo, np);
    frac_n4_xor_into(cur->inner, top->xi, np);
    if (top->prev_prov) memcpy(cur->prov, top->prev_prov, cur->n_blocks);
    cur->epoch = top->prev_epoch;
    free(top->xo);
    free(top->xi);
    free(top->prev_prov);
    h->n--;
    h->bytes -= 2u * np * sizeof(FracParticle16) + cur->n_blocks;
    return 0;
}

static inline size_t frac_n4_hist_unfold_all(FracN4Slab *cur, FracXorHistory *h) {
    size_t steps = 0u;
    if (!cur || !h) return 0u;
    while (h->n > 0u) {
        if (frac_n4_hist_unfold_one(cur, h) != 0) break;
        steps++;
    }
    return steps;
}

#ifdef __cplusplus
}
#endif

#endif /* FRAC_N4_SLAB_H */
