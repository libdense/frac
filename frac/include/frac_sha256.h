#ifndef FRAC_SHA256_H
#define FRAC_SHA256_H

// ============================================================================
// frac_sha256.h — Self-contained RFC 6234 SHA-256, HMAC-SHA256, Softspace
//                 "jolt.creature.v2\0" Merkle Hashing, and Co-Rotating HTTPC02
// ============================================================================

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint32_t state[8];
    uint64_t bitlen;
    uint8_t  buf[64];
    size_t   buflen;
} FracSha256Ctx;

static const uint32_t FRAC_SHA256_K[64] = {
    0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
    0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u, 0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
    0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
    0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
    0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u, 0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
    0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
    0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
    0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u, 0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u
};

static inline uint32_t frac_rotr32(uint32_t x, uint32_t n) {
    return (x >> n) | (x << (32u - n));
}

static inline void frac_sha256_transform(uint32_t state[8], const uint8_t blk[64]) {
    uint32_t w[64];
    for (int i = 0; i < 16; ++i) {
        w[i] = ((uint32_t)blk[4 * i + 0] << 24) |
               ((uint32_t)blk[4 * i + 1] << 16) |
               ((uint32_t)blk[4 * i + 2] << 8)  |
               ((uint32_t)blk[4 * i + 3]);
    }
    for (int i = 16; i < 64; ++i) {
        uint32_t s0 = frac_rotr32(w[i - 15], 7) ^ frac_rotr32(w[i - 15], 18) ^ (w[i - 15] >> 3);
        uint32_t s1 = frac_rotr32(w[i - 2], 17) ^ frac_rotr32(w[i - 2], 19) ^ (w[i - 2] >> 10);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    uint32_t a = state[0], b = state[1], c = state[2], d = state[3];
    uint32_t e = state[4], f = state[5], g = state[6], h = state[7];
    for (int i = 0; i < 64; ++i) {
        uint32_t S1 = frac_rotr32(e, 6) ^ frac_rotr32(e, 11) ^ frac_rotr32(e, 25);
        uint32_t ch = (e & f) ^ ((~e) & g);
        uint32_t t1 = h + S1 + ch + FRAC_SHA256_K[i] + w[i];
        uint32_t S0 = frac_rotr32(a, 2) ^ frac_rotr32(a, 13) ^ frac_rotr32(a, 22);
        uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
        uint32_t t2 = S0 + maj;
        h = g; g = f; f = e; e = d + t1;
        d = c; c = b; b = a; a = t1 + t2;
    }
    state[0] += a; state[1] += b; state[2] += c; state[3] += d;
    state[4] += e; state[5] += f; state[6] += g; state[7] += h;
}

static inline void frac_sha256_init(FracSha256Ctx *ctx) {
    ctx->state[0] = 0x6a09e667u; ctx->state[1] = 0xbb67ae85u;
    ctx->state[2] = 0x3c6ef372u; ctx->state[3] = 0xa54ff53au;
    ctx->state[4] = 0x510e527fu; ctx->state[5] = 0x9b05688cu;
    ctx->state[6] = 0x1f83d9abu; ctx->state[7] = 0x5be0cd19u;
    ctx->bitlen = 0;
    ctx->buflen = 0;
}

static inline void frac_sha256_update(FracSha256Ctx *ctx, const void *data, size_t len) {
    const uint8_t *p = (const uint8_t *)data;
    while (len > 0) {
        size_t take = 64u - ctx->buflen;
        if (take > len) take = len;
        memcpy(ctx->buf + ctx->buflen, p, take);
        ctx->buflen += take;
        p += take;
        len -= take;
        if (ctx->buflen == 64u) {
            frac_sha256_transform(ctx->state, ctx->buf);
            ctx->bitlen += 512ull;
            ctx->buflen = 0;
        }
    }
}

static inline void frac_sha256_final(FracSha256Ctx *ctx, uint8_t out[32]) {
    uint64_t total_bits = ctx->bitlen + (uint64_t)ctx->buflen * 8ull;
    ctx->buf[ctx->buflen++] = 0x80u;
    if (ctx->buflen > 56u) {
        while (ctx->buflen < 64u) ctx->buf[ctx->buflen++] = 0u;
        frac_sha256_transform(ctx->state, ctx->buf);
        ctx->buflen = 0;
    }
    while (ctx->buflen < 56u) ctx->buf[ctx->buflen++] = 0u;
    for (int i = 0; i < 8; ++i) {
        ctx->buf[56 + i] = (uint8_t)((total_bits >> (56 - 8 * i)) & 0xFFu);
    }
    frac_sha256_transform(ctx->state, ctx->buf);
    for (int i = 0; i < 8; ++i) {
        out[4 * i + 0] = (uint8_t)((ctx->state[i] >> 24) & 0xFFu);
        out[4 * i + 1] = (uint8_t)((ctx->state[i] >> 16) & 0xFFu);
        out[4 * i + 2] = (uint8_t)((ctx->state[i] >> 8)  & 0xFFu);
        out[4 * i + 3] = (uint8_t)(ctx->state[i] & 0xFFu);
    }
}

static inline void frac_sha256_oneshot(const void *data, size_t len, uint8_t out[32]) {
    FracSha256Ctx ctx;
    frac_sha256_init(&ctx);
    frac_sha256_update(&ctx, data, len);
    frac_sha256_final(&ctx, out);
}

static inline void frac_hmac_sha256(const uint8_t *key, size_t key_len,
                                    const void *msg, size_t msg_len,
                                    uint8_t out[32]) {
    uint8_t k_pad[64];
    memset(k_pad, 0, sizeof(k_pad));
    if (key_len > 64u) {
        frac_sha256_oneshot(key, key_len, k_pad);
    } else {
        memcpy(k_pad, key, key_len);
    }
    uint8_t ipad[64], opad[64];
    for (int i = 0; i < 64; ++i) {
        ipad[i] = k_pad[i] ^ 0x36u;
        opad[i] = k_pad[i] ^ 0x5Cu;
    }
    uint8_t inner[32];
    FracSha256Ctx ctx;
    frac_sha256_init(&ctx);
    frac_sha256_update(&ctx, ipad, 64);
    frac_sha256_update(&ctx, msg, msg_len);
    frac_sha256_final(&ctx, inner);

    frac_sha256_init(&ctx);
    frac_sha256_update(&ctx, opad, 64);
    frac_sha256_update(&ctx, inner, 32);
    frac_sha256_final(&ctx, out);
}

static inline void frac_hex_encode(const uint8_t *in, size_t len, char *out) {
    static const char H[] = "0123456789abcdef";
    for (size_t i = 0; i < len; ++i) {
        out[2 * i + 0] = H[(in[i] >> 4) & 0xFu];
        out[2 * i + 1] = H[in[i] & 0xFu];
    }
    out[2 * len] = '\0';
}

// Co-rotating HTTPC02 binary-lifted state transition (`httpc.corot.step.v2` + `httpc.airgap.next.bin.v2`)
static inline void frac_httpc02_corot_advance(uint8_t sync_root[32],
                                              const uint8_t lease_id[32],
                                              uint32_t delta_strokes,
                                              const uint8_t obs32[32]) {
    static const uint8_t kCorotPrefix[20] = {
        'h','t','t','p','c','.','c','o','r','o','t','.','s','t','e','p','.','v','2', 0u
    };
    static const uint8_t kNextPrefix[25] = {
        'h','t','t','p','c','.','a','i','r','g','a','p','.','n','e','x','t','.','b','i','n','.','v','2', 0u
    };
    for (uint32_t b = 0; b < 32u; ++b) {
        if ((delta_strokes >> b) & 1u) {
            uint32_t step_val = 1u << b;
            uint8_t msg[89];
            memcpy(msg, kCorotPrefix, 20);
            memcpy(msg + 20, sync_root, 32);
            memcpy(msg + 52, lease_id, 32);
            msg[84] = (uint8_t)(b & 0xFFu);
            msg[85] = (uint8_t)((step_val >> 24) & 0xFFu);
            msg[86] = (uint8_t)((step_val >> 16) & 0xFFu);
            msg[87] = (uint8_t)((step_val >> 8)  & 0xFFu);
            msg[88] = (uint8_t)(step_val & 0xFFu);
            frac_sha256_oneshot(msg, 89, sync_root);
        }
    }
    if (obs32) {
        uint8_t msg[89];
        memcpy(msg, kNextPrefix, 25);
        memcpy(msg + 25, sync_root, 32);
        memcpy(msg + 57, obs32, 32);
        frac_sha256_oneshot(msg, 89, sync_root);
    }
}

// Pack canonical 4,096-byte HTTPC02 boundary frame (`HTTPC02\n` magic, 184B header + deterministic pad)
static inline void frac_httpc02_pack_frame(uint8_t frame_out[4096],
                                           const uint8_t world_id[32],
                                           const uint8_t lease_id[32],
                                           const uint8_t prev_sync_root[32],
                                           const uint8_t next_sync_root[32],
                                           const uint8_t merkle_root[32],
                                           uint64_t boundary_seq,
                                           uint64_t instructions_retired,
                                           uint32_t payload_len,
                                           const uint8_t *payload) {
    memset(frame_out, 0, 4096);
    memcpy(frame_out + 0, "HTTPC02\n", 8);
    // flags: HTTPC02_BIN_FLAG = 0x80020000
    frame_out[8] = 0x80u; frame_out[9] = 0x02u; frame_out[10] = 0x00u; frame_out[11] = 0x00u;
    uint32_t clamped = (payload_len > (4096u - 184u)) ? (4096u - 184u) : payload_len;
    frame_out[12] = (uint8_t)((clamped >> 24) & 0xFFu);
    frame_out[13] = (uint8_t)((clamped >> 16) & 0xFFu);
    frame_out[14] = (uint8_t)((clamped >> 8)  & 0xFFu);
    frame_out[15] = (uint8_t)(clamped & 0xFFu);
    for (int i = 0; i < 8; ++i) {
        frame_out[16 + i] = (uint8_t)((boundary_seq >> (56 - 8 * i)) & 0xFFu);
        frame_out[24 + i] = (uint8_t)((instructions_retired >> (56 - 8 * i)) & 0xFFu);
    }
    memcpy(frame_out + 32,  world_id, 32);
    memcpy(frame_out + 64,  lease_id, 32);
    memcpy(frame_out + 96,  prev_sync_root, 32);
    memcpy(frame_out + 128, next_sync_root, 32);
    memcpy(frame_out + 160, merkle_root, 24);
    if (payload && clamped > 0u) {
        memcpy(frame_out + 184, payload, clamped);
    }
    // Deterministic httpc.pad.v2 fill for remaining tail bytes
    static const uint8_t kPadPrefix[13] = {'h','t','t','p','c','.','p','a','d','.','v','2', 0u};
    size_t pos = 184u + clamped;
    uint32_t ctr = 0;
    while (pos < 4096u) {
        uint8_t seed[49];
        memcpy(seed, kPadPrefix, 13);
        memcpy(seed + 13, next_sync_root, 32);
        seed[45] = (uint8_t)((ctr >> 24) & 0xFFu);
        seed[46] = (uint8_t)((ctr >> 16) & 0xFFu);
        seed[47] = (uint8_t)((ctr >> 8)  & 0xFFu);
        seed[48] = (uint8_t)(ctr & 0xFFu);
        uint8_t pad[32];
        frac_sha256_oneshot(seed, 49, pad);
        size_t take = 4096u - pos;
        if (take > 32u) take = 32u;
        memcpy(frame_out + pos, pad, take);
        pos += take;
        ctr++;
    }
}

#ifdef __cplusplus
}
#endif

#endif // FRAC_SHA256_H
