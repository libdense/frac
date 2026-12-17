// ============================================================================
// frac_r15_pbit_softshape.h — Frac v2.3 / Softspace-OS R15 Integration
//   1. pbit (ce283a7) 26-bit standalone Pass-H 16 B normal-shell [1.0, 2.0) carrier (128/128 refusal)
//   2. softshape (21dd195) 512 B 6-law procedural tile codec (VACUUM fast-skip, CONST64, AFFINE64, DIRECT)
//   3. Softspace-OS R15 Hypervisor HWM1-64 Guest<->Host Bridge (Intel VMX + AMD SVM + virtio-gpu/VirGL)
// ============================================================================
#ifndef FRAC_R15_PBIT_SOFTSHAPE_H
#define FRAC_R15_PBIT_SOFTSHAPE_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint32_t lane[4];
} frac_pbit_passh16_t;

#define FRAC_SSHAPE_WORDS       64u
#define FRAC_SSHAPE_LAW_VACUUM  0u
#define FRAC_SSHAPE_LAW_CONST64 1u
#define FRAC_SSHAPE_LAW_AFFINE  2u
#define FRAC_SSHAPE_LAW_DIRECT  4u
#define FRAC_SSHAPE_MAX_DELTAS  16u

typedef struct {
    uint8_t  law;
    uint8_t  delta_cnt;
    uint8_t  n3a_trit;
    uint8_t  pad0;
    uint32_t imp9_mac32;
    uint64_t p0;
    uint64_t p1;
    uint8_t  delta_idx[FRAC_SSHAPE_MAX_DELTAS];
    uint64_t delta_xor[FRAC_SSHAPE_MAX_DELTAS];
    uint64_t direct_words[FRAC_SSHAPE_WORDS];
} frac_softshape_tile_t;

/* Exact 64 B HWM1-64 Hypercall Frame shared with Softspace-OS R15 ss_vmx_hv */
typedef struct {
    uint32_t magic;       /* 0x314D5748 ("HWM1") */
    uint32_t dev_kind;    /* 0=virtio-blk, 1=virtio-net, 2=virtio-gpu/VirGL */
    uint64_t guest_gpa;
    uint64_t host_tag;
    uint32_t payload_len;
    uint32_t flags;
    uint64_t seq_no;
    uint64_t seal_lo;
    uint64_t seal_hi;
    uint64_t reserved;
} frac_hv_hwm1_64_t;

void     frac_pbit_passh_encode(uint64_t payload, uint32_t salt3, frac_pbit_passh16_t *out);
int      frac_pbit_passh_decode(const frac_pbit_passh16_t *in, uint32_t salt3, uint64_t *out_payload);
void     frac_softshape_encode_512b(const uint64_t in_words[FRAC_SSHAPE_WORDS], frac_softshape_tile_t *tile);
int      frac_softshape_decode_512b(const frac_softshape_tile_t *tile, uint64_t out_words[FRAC_SSHAPE_WORDS]);
uint64_t frac_softshape_probe_word_o1(const frac_softshape_tile_t *tile, uint32_t word_idx);
void     frac_hv_build_hwm1_frame(frac_hv_hwm1_64_t *f, uint32_t dev_kind, uint64_t gpa, uint32_t len, uint64_t seq);
int      frac_hv_verify_hwm1_frame(const frac_hv_hwm1_64_t *f);
int      frac_run_r15_verify_and_bench(void);

#ifdef __cplusplus
}
#endif

#endif /* FRAC_R15_PBIT_SOFTSHAPE_H */
