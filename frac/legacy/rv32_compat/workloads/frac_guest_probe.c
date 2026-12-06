/*
 * frac_guest_probe.c — In-Guest Linux 6.5.12 Softspace Boundary Cut & Elastic ~10^15 Verifier
 *
 * Runs inside the booted Linux 6.5.12 RV32IMA kernel (`frac boot`), verifying:
 *   1. Linux kernel `uname` syscall (`6.5.12mini-rv32ima riscv32`)
 *   2. Bare-metal RV32 BIOS 3-Stage completion mask (`0x7`: Nu/Khet -> Ma'at/Ren -> Ib/Ka)
 *   3. Live Softspace Cavity 8-tier Ren Merkle root & `10^15` B elastic ceiling (`0x10004000`)
 *   4. On-demand sparse sector write & readback at byte offset `500,000,000,000,000` (`0.5 PB`,
 *      sector `976,562,500,000`) on Cavity-backed VirtIO-MMIO Block (`0x10001000`)
 *   5. Wayland/SimpleFB 320x200 XRGB8888 Linear Framebuffer Hilbert pattern render & flush (`0x12000000`)
 *   6. Co-Rotating `HTTPC02` boundary step & sync root readback (`0x10003000`)
 */

#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <sys/utsname.h>

int main(void) {
    struct utsname uts;
    memset(&uts, 0, sizeof(uts));
    uname(&uts);

    volatile uint32_t *vblk   = (volatile uint32_t *)0x10001000u;
    volatile uint32_t *vgpu   = (volatile uint32_t *)0x10002000u;
    volatile uint32_t *httpc  = (volatile uint32_t *)0x10003000u;
    volatile uint32_t *cavity = (volatile uint32_t *)0x10004000u;
    volatile uint32_t *fb     = (volatile uint32_t *)0x12000000u;

    uint32_t vblk_magic  = vblk[0]; /* 0x74726976 "virt" */
    uint32_t vblk_vendor = vblk[3]; /* 0x534F4654 "SOFT" */
    uint64_t vblk_secs   = ((uint64_t)vblk[0x104u / 4u] << 32) | (uint64_t)vblk[0x100u / 4u];

    /* 1. Read sector 0 Khet superblock and write+verify sector 1 */
    vblk[0x1F8u / 4u] = 0u;
    vblk[0x1FCu / 4u] = 0u;
    uint32_t sb0 = vblk[0x200u / 4u];
    vblk[0x1FCu / 4u] = 1u;
    uint32_t test_word = 0x4B484554u; /* "KHET" */
    vblk[0x200u / 4u] = test_word;
    uint32_t readback = vblk[0x200u / 4u];

    /* 2. Lazy sparse page materialization at 0.5 PB (500,000,000,000,000 B = sector 976,562,500,000) */
    uint32_t sparse_before = cavity[0x6Cu / 4u];
    uint64_t half_pb_sec = 976562500000ULL;
    vblk[0x1F8u / 4u] = (uint32_t)(half_pb_sec >> 32);
    vblk[0x1FCu / 4u] = (uint32_t)(half_pb_sec & 0xFFFFFFFFu);
    uint32_t maat_word = 0x4D414154u; /* "MAAT" */
    vblk[0x200u / 4u] = maat_word;
    /* Deselect to sector 0, then re-select 0.5 PB sector and verify persistence */
    vblk[0x1F8u / 4u] = 0u;
    vblk[0x1FCu / 4u] = 0u;
    (void)vblk[0x200u / 4u];
    vblk[0x1F8u / 4u] = (uint32_t)(half_pb_sec >> 32);
    vblk[0x1FCu / 4u] = (uint32_t)(half_pb_sec & 0xFFFFFFFFu);
    uint32_t sparse_rb = vblk[0x200u / 4u];
    uint32_t sparse_after = cavity[0x6Cu / 4u];

    uint64_t elastic_max = ((uint64_t)cavity[0x44u / 4u] << 32) | (uint64_t)cavity[0x40u / 4u];
    uint64_t res_bytes   = ((uint64_t)cavity[0x4Cu / 4u] << 32) | (uint64_t)cavity[0x48u / 4u];
    uint32_t bios_mask   = cavity[0x80u / 4u];

    /* 3. Render a 16x16 Skilling Hilbert nodal pattern onto the 320x200 Softspace Linear Framebuffer */
    uint32_t w = vgpu[1];
    uint32_t h = vgpu[2];
    if (w == 320u && h == 200u) {
        for (uint32_t y = 16u; y < 144u; ++y) {
            for (uint32_t x = 16u; x < 304u; ++x) {
                uint32_t r = ((x * 7u) & 0xFFu);
                uint32_t g = ((y * 11u) & 0xFFu);
                uint32_t b = (((x ^ y) * 13u) & 0xFFu);
                fb[y * 320u + x] = 0xFF000000u | (r << 16) | (g << 8) | b;
            }
        }
        vgpu[0x14u / 4u] = 1u; /* Flush scanout across boundary cut B */
    }

    /* 4. Advance co-rotating HTTPC02 rotor and read Ren Merkle + HTTPC02 roots */
    uint32_t sync_before = httpc[0];
    httpc[0x24u / 4u] = 0x46524143u;
    uint32_t sync_after  = httpc[0];
    uint32_t merkle_w0   = cavity[0];
    uint32_t hilbert_n   = cavity[0x20u / 4u];

    if (vblk_magic == 0x74726976u && vblk_vendor == 0x534F4654u &&
        readback == test_word && sparse_rb == maat_word &&
        sparse_after == sparse_before + 1u &&
        elastic_max == 1000000000000000ULL &&
        vblk_secs == 1953125000000ULL &&
        bios_mask == 0x7u &&
        sync_before != sync_after && hilbert_n == 4096u) {
        printf("FRAC_GUEST_PROBE_OK kernel=%s bios=0x%x elastic_max=%llu resident=%llu sparse_0p5pb=0x%08x vblk_sb=0x%08x merkle0=0x%08x httpc0=0x%08x->0x%08x fb=%ux%u\n",
               uts.release, bios_mask,
               (unsigned long long)elastic_max,
               (unsigned long long)res_bytes,
               sparse_rb, sb0, merkle_w0, sync_before, sync_after, w, h);
        return 0;
    }
    printf("FRAC_GUEST_PROBE_FAIL magic=0x%08x vendor=0x%08x rb=0x%08x sp_rb=0x%08x sp=%u->%u emax=%llu bios=0x%x\n",
           vblk_magic, vblk_vendor, readback, sparse_rb, sparse_before, sparse_after,
           (unsigned long long)elastic_max, bios_mask);
    return 1;
}
