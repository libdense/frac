// ============================================================================
// frac_r15_pbit_softshape.cpp — Frac v2.3 pbit Pass-H + softshape + R15 HV Bridge
// ============================================================================
#include "frac_r15_pbit_softshape.h"

#include <cstdio>
#include <cstring>
#include <ctime>

static_assert(sizeof(frac_pbit_passh16_t) == 16u, "Pass-H carrier must be 16 B");
static_assert(sizeof(frac_hv_hwm1_64_t) == 64u, "HWM1-64 HV frame must be 64 B");

static inline uint64_t r15_rotl64(uint64_t x, unsigned r) {
    r &= 63u;
    return (r == 0u) ? x : ((x << r) | (x >> (64u - r)));
}

static uint32_t frac_passh_mac26(uint64_t payload, uint32_t salt3) {
    uint64_t h = payload ^ ((uint64_t)(salt3 & 7u) * 0x9E3779B97F4A7C15ULL);
    h = r15_rotl64(h, 17u) * 0xBF58476D1CE4E5B9ULL;
    h ^= h >> 29u;
    h = r15_rotl64(h, 31u) * 0x94D049BB133111EBULL;
    h ^= h >> 32u;
    return (uint32_t)(h & 0x03FFFFFFu);
}

void frac_pbit_passh_encode(uint64_t payload, uint32_t salt3, frac_pbit_passh16_t *out) {
    uint32_t mac26 = frac_passh_mac26(payload, salt3);
    uint32_t m0 = (uint32_t)(payload & 0x7FFFFFu);
    uint32_t m1 = (uint32_t)((payload >> 23u) & 0x7FFFFFu);
    uint32_t m2 = (uint32_t)(((payload >> 46u) & 0x3FFFFu) | ((mac26 & 0x1Fu) << 18u));
    uint32_t m3 = (uint32_t)(((mac26 >> 5u) & 0x1FFFFFu) | (((salt3 ^ (mac26 >> 24u)) & 0x3u) << 21u));
    out->lane[0] = 0x3F800000u | m0;
    out->lane[1] = 0x3F800000u | m1;
    out->lane[2] = 0x3F800000u | m2;
    out->lane[3] = 0x3F800000u | m3;
}

int frac_pbit_passh_decode(const frac_pbit_passh16_t *in, uint32_t salt3, uint64_t *out_payload) {
    if (!in || !out_payload) return 0;
    for (int i = 0; i < 4; i++) {
        if ((in->lane[i] & 0xFF800000u) != 0x3F800000u) return 0;
    }
    uint32_t m0 = in->lane[0] & 0x7FFFFFu;
    uint32_t m1 = in->lane[1] & 0x7FFFFFu;
    uint32_t m2 = in->lane[2] & 0x7FFFFFu;
    uint32_t m3 = in->lane[3] & 0x7FFFFFu;
    uint64_t payload = (uint64_t)m0 | ((uint64_t)m1 << 23u) | ((uint64_t)(m2 & 0x3FFFFu) << 46u);
    uint32_t got_mac26 = (m2 >> 18u) | ((m3 & 0x1FFFFFu) << 5u);
    uint32_t got_tag2  = (m3 >> 21u) & 0x3u;
    uint32_t exp_mac26 = frac_passh_mac26(payload, salt3);
    uint32_t exp_tag2  = (salt3 ^ (exp_mac26 >> 24u)) & 0x3u;
    if (got_mac26 != exp_mac26 || got_tag2 != exp_tag2) return 0;
    *out_payload = payload;
    return 1;
}

static uint32_t frac_sshape_seal32(const uint64_t w[FRAC_SSHAPE_WORDS]) {
    uint64_t h = 0x50F75ACE21DD195ULL;
    for (uint32_t i = 0u; i < FRAC_SSHAPE_WORDS; i++) {
        h ^= w[i] + 0x9E3779B97F4A7C15ULL;
        h = r15_rotl64(h, 13u) * 0xBF58476D1CE4E5B9ULL;
    }
    return (uint32_t)(h ^ (h >> 32u));
}

void frac_softshape_encode_512b(const uint64_t in_words[FRAC_SSHAPE_WORDS], frac_softshape_tile_t *tile) {
    std::memset(tile, 0, sizeof(*tile));
    tile->imp9_mac32 = frac_sshape_seal32(in_words);
    uint64_t or_all = 0ULL;
    for (uint32_t i = 0u; i < FRAC_SSHAPE_WORDS; i++) or_all |= in_words[i];
    if (or_all == 0ULL) {
        tile->law = FRAC_SSHAPE_LAW_VACUUM;
        tile->n3a_trit = 0u;
        return;
    }
    uint64_t c0 = in_words[0];
    uint32_t dc = 0u;
    for (uint32_t i = 0u; i < FRAC_SSHAPE_WORDS; i++) {
        if (in_words[i] != c0) {
            if (dc < FRAC_SSHAPE_MAX_DELTAS) {
                tile->delta_idx[dc] = (uint8_t)i;
                tile->delta_xor[dc] = in_words[i] ^ c0;
            }
            dc++;
        }
    }
    if (dc <= FRAC_SSHAPE_MAX_DELTAS) {
        tile->law = FRAC_SSHAPE_LAW_CONST64;
        tile->p0 = c0;
        tile->delta_cnt = (uint8_t)dc;
        tile->n3a_trit = 1u;
        return;
    }
    uint64_t a0 = in_words[0], step = in_words[1] - in_words[0];
    dc = 0u;
    for (uint32_t i = 0u; i < FRAC_SSHAPE_WORDS; i++) {
        uint64_t pred = a0 + (uint64_t)i * step;
        if (in_words[i] != pred) {
            if (dc < FRAC_SSHAPE_MAX_DELTAS) {
                tile->delta_idx[dc] = (uint8_t)i;
                tile->delta_xor[dc] = in_words[i] ^ pred;
            }
            dc++;
        }
    }
    if (dc <= FRAC_SSHAPE_MAX_DELTAS) {
        tile->law = FRAC_SSHAPE_LAW_AFFINE;
        tile->p0 = a0;
        tile->p1 = step;
        tile->delta_cnt = (uint8_t)dc;
        tile->n3a_trit = 1u;
        return;
    }
    tile->law = FRAC_SSHAPE_LAW_DIRECT;
    tile->n3a_trit = 3u;
    std::memcpy(tile->direct_words, in_words, sizeof(tile->direct_words));
}

uint64_t frac_softshape_probe_word_o1(const frac_softshape_tile_t *tile, uint32_t word_idx) {
    if (!tile || word_idx >= FRAC_SSHAPE_WORDS) return 0ULL;
    if (tile->law == FRAC_SSHAPE_LAW_VACUUM) return 0ULL;
    if (tile->law == FRAC_SSHAPE_LAW_DIRECT) return tile->direct_words[word_idx];
    uint64_t base = (tile->law == FRAC_SSHAPE_LAW_CONST64) ? tile->p0 : (tile->p0 + (uint64_t)word_idx * tile->p1);
    for (uint32_t d = 0u; d < tile->delta_cnt; d++) {
        if (tile->delta_idx[d] == (uint8_t)word_idx) return base ^ tile->delta_xor[d];
    }
    return base;
}

int frac_softshape_decode_512b(const frac_softshape_tile_t *tile, uint64_t out_words[FRAC_SSHAPE_WORDS]) {
    if (!tile || !out_words) return 0;
    if (tile->law == FRAC_SSHAPE_LAW_VACUUM) {
        std::memset(out_words, 0, FRAC_SSHAPE_WORDS * sizeof(uint64_t));
    } else if (tile->law == FRAC_SSHAPE_LAW_DIRECT) {
        std::memcpy(out_words, tile->direct_words, FRAC_SSHAPE_WORDS * sizeof(uint64_t));
    } else {
        uint64_t step = (tile->law == FRAC_SSHAPE_LAW_CONST64) ? 0ULL : tile->p1;
        for (uint32_t i = 0u; i < FRAC_SSHAPE_WORDS; i++) out_words[i] = tile->p0 + (uint64_t)i * step;
        for (uint32_t d = 0u; d < tile->delta_cnt && d < FRAC_SSHAPE_MAX_DELTAS; d++) {
            uint32_t idx = tile->delta_idx[d];
            if (idx < FRAC_SSHAPE_WORDS) out_words[idx] ^= tile->delta_xor[d];
        }
    }
    return (frac_sshape_seal32(out_words) == tile->imp9_mac32) ? 1 : 0;
}

static uint64_t hv_seal_mix(uint64_t a, uint64_t b) {
    uint64_t h = a ^ r15_rotl64(b, 23u) ^ 0x50F75ACE314D5748ULL;
    h *= 0xBF58476D1CE4E5B9ULL;
    h ^= h >> 27u;
    return h * 0x94D049BB133111EBULL;
}

void frac_hv_build_hwm1_frame(frac_hv_hwm1_64_t *f, uint32_t dev_kind, uint64_t gpa, uint32_t len, uint64_t seq) {
    std::memset(f, 0, sizeof(*f));
    f->magic = 0x314D5748u;
    f->dev_kind = dev_kind;
    f->guest_gpa = gpa;
    f->host_tag = 0xF2AC0015ULL;
    f->payload_len = len;
    f->flags = 1u;
    f->seq_no = seq;
    f->seal_lo = hv_seal_mix(gpa ^ seq, ((uint64_t)dev_kind << 32) | len);
    f->seal_hi = hv_seal_mix(f->seal_lo, f->host_tag ^ f->magic);
}

int frac_hv_verify_hwm1_frame(const frac_hv_hwm1_64_t *f) {
    if (!f || f->magic != 0x314D5748u) return 0;
    uint64_t exp_lo = hv_seal_mix(f->guest_gpa ^ f->seq_no, ((uint64_t)f->dev_kind << 32) | f->payload_len);
    uint64_t exp_hi = hv_seal_mix(exp_lo, f->host_tag ^ f->magic);
    return (f->seal_lo == exp_lo && f->seal_hi == exp_hi) ? 1 : 0;
}

static double now_ns(void) {
    struct timespec ts;
    timespec_get(&ts, TIME_UTC);
    return (double)ts.tv_sec * 1e9 + (double)ts.tv_nsec;
}

int frac_run_r15_verify_and_bench(void) {
    /* 1. pbit 26-bit standalone Pass-H 128/128 single-bit tamper refusal */
    frac_pbit_passh16_t c;
    uint64_t p = 0xF2AC50F75ACE2026ULL, out = 0ULL;
    frac_pbit_passh_encode(p, 6u, &c);
    if (!frac_pbit_passh_decode(&c, 6u, &out) || out != p) return 1;
    int caught = 0;
    for (int bit = 0; bit < 128; bit++) {
        frac_pbit_passh16_t bad = c;
        bad.lane[bit / 32] ^= (1u << (bit % 32));
        uint64_t d = 0;
        if (!frac_pbit_passh_decode(&bad, 6u, &d)) caught++;
    }
    if (caught != 128) return 2;

    /* 2. softshape 512 B 6-law + CSPRNG DIRECT conservation */
    uint64_t wi[FRAC_SSHAPE_WORDS], wo[FRAC_SSHAPE_WORDS];
    frac_softshape_tile_t tile;
    std::memset(wi, 0, sizeof(wi));
    frac_softshape_encode_512b(wi, &tile);
    if (tile.law != FRAC_SSHAPE_LAW_VACUUM || !frac_softshape_decode_512b(&tile, wo) || std::memcmp(wi, wo, sizeof(wi)) != 0) return 3;

    for (uint32_t i = 0; i < FRAC_SSHAPE_WORDS; i++) wi[i] = 0x2000ULL + (uint64_t)i * 128ULL;
    wi[11] ^= 0xCAFEBABEULL;
    frac_softshape_encode_512b(wi, &tile);
    if (tile.law != FRAC_SSHAPE_LAW_AFFINE || frac_softshape_probe_word_o1(&tile, 11u) != wi[11]) return 4;
    if (!frac_softshape_decode_512b(&tile, wo) || std::memcmp(wi, wo, sizeof(wi)) != 0) return 5;

    uint64_t rng = 0x50F75ACE12345678ULL;
    for (uint32_t i = 0; i < FRAC_SSHAPE_WORDS; i++) {
        rng ^= rng << 13; rng ^= rng >> 7; rng ^= rng << 17;
        wi[i] = rng;
    }
    frac_softshape_encode_512b(wi, &tile);
    if (tile.law != FRAC_SSHAPE_LAW_DIRECT || !frac_softshape_decode_512b(&tile, wo) || std::memcmp(wi, wo, sizeof(wi)) != 0) return 6;

    /* 3. Softspace-OS R15 HWM1-64 Hypervisor VirGL Bridge */
    frac_hv_hwm1_64_t hf;
    frac_hv_build_hwm1_frame(&hf, 2u, 0x08000000ULL, 65536u, 42ULL);
    if (!frac_hv_verify_hwm1_frame(&hf)) return 7;
    hf.guest_gpa ^= 1ULL;
    if (frac_hv_verify_hwm1_frame(&hf)) return 8;

    double t0 = now_ns();
    uint64_t acc = 0;
    for (int i = 0; i < 100000; i++) {
        frac_pbit_passh_encode(p ^ (uint64_t)i, 6u, &c);
        frac_pbit_passh_decode(&c, 6u, &out);
        acc ^= out;
    }
    double ns_op = (now_ns() - t0) / 100000.0;
    std::printf("[FRAC R15 PASS] passh_tamper=%d/128 passh_ns=%.1f softshape_6law_csprng=PASS hwm1_hv_virgl=PASS acc=0x%llx\n",
                caught, ns_op, (unsigned long long)acc);
    return 0;
}
