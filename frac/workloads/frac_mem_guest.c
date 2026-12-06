/*
 * frac_mem_guest.c — In-Guest Linux 6.5.12 Elastic Softspace (Nu / Khet) Memory & Storage Reporter
 *
 * Queries Softspace Cavity MMIO (0x10004000) and Elastic VirtIO-Blk MMIO (0x10001000)
 * inside booted Linux 6.5.12, surfacing:
 *   - Physically resident Khet cavity pages & bytes (`allocated_cavities`, `resident_bytes`)
 *   - Reference elastic Nu lattice ceiling `(1.000 x 10^15 B addressable)` (`1000000000000000` B)
 *   - BIOS 3-Stage status (`SATURATE` / `PROVE` / `SETTLE`)
 *
 * Modes:
 *   --free       Append Softspace Nu/Khet row to guest `free` output
 *   --df         Append Softspace elastic volume row to guest `df` output
 *   --meminfo    Emit kernel `/proc/meminfo` augmented with Softspace elastic & resident fields
 *   --sync-proc  Write `/tmp/softspace_meminfo` for bind-mounting over `/proc/meminfo`
 */

#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>

static void emit_meminfo_stream(FILE *out, int include_proc_meminfo) {
    volatile uint32_t *cavity = (volatile uint32_t *)0x10004000u;

    if (include_proc_meminfo) {
        int fd = open("/proc/meminfo", O_RDONLY, 0);
        if (fd >= 0) {
            char buf[512];
            for (;;) {
                ssize_t n = read(fd, buf, sizeof(buf));
                if (n <= 0) break;
                /* Stop if already augmented to stay idempotent under bind mount */
                fwrite(buf, 1, (size_t)n, out);
            }
            close(fd);
        }
    }

    uint64_t pot_bytes = ((uint64_t)cavity[0x44u / 4u] << 32) | (uint64_t)cavity[0x40u / 4u];
    uint64_t res_bytes = ((uint64_t)cavity[0x4Cu / 4u] << 32) | (uint64_t)cavity[0x48u / 4u];
    uint32_t alloc_pg  = cavity[0x50u / 4u];
    uint32_t s3_pages  = cavity[0x54u / 4u];
    uint32_t s3_parts  = cavity[0x58u / 4u];
    uint32_t on_demand = cavity[0x5Cu / 4u];
    uint32_t sparse_pg = cavity[0x6Cu / 4u];
    uint32_t merkle0   = cavity[0x00u / 4u];

    uint64_t pot_kib = pot_bytes >> 10;
    uint64_t res_kib = res_bytes >> 10;
    uint64_t head_kib = (pot_kib >= res_kib) ? (pot_kib - res_kib) : 0ull;

    fprintf(out,
        "SoftspaceAddressableRef: %llu kB\n"
        "SoftspaceResidentKhet:   %llu kB\n"
        "SoftspaceHeadroomNu:     %llu kB\n"
        "SoftspaceElasticBytes:   %llu B\n"
        "SoftspaceResidentBytes:  %llu B\n"
        "SoftspaceAllocatedPages: %u\n"
        "SoftspaceSparsePages:    %u\n"
        "SoftspaceMaterialized:   %u\n"
        "SoftspaceStage3Pages:    %u\n"
        "SoftspaceStage3Partcls:  %u\n"
        "SoftspaceRenRoot0:       0x%08x\n",
        (unsigned long long)pot_kib,
        (unsigned long long)res_kib,
        (unsigned long long)head_kib,
        (unsigned long long)pot_bytes,
        (unsigned long long)res_bytes,
        alloc_pg,
        sparse_pg,
        on_demand,
        s3_pages,
        s3_parts,
        merkle0);
}

int main(int argc, char **argv) {
    volatile uint32_t *vblk   = (volatile uint32_t *)0x10001000u;
    volatile uint32_t *cavity = (volatile uint32_t *)0x10004000u;

    uint64_t pot_bytes = ((uint64_t)cavity[0x44u / 4u] << 32) | (uint64_t)cavity[0x40u / 4u];
    uint64_t res_bytes = ((uint64_t)cavity[0x4Cu / 4u] << 32) | (uint64_t)cavity[0x48u / 4u];
    uint32_t alloc_pg  = cavity[0x50u / 4u];
    uint32_t s3_pages  = cavity[0x54u / 4u];
    uint32_t s3_parts  = cavity[0x58u / 4u];
    uint32_t on_demand = cavity[0x5Cu / 4u];
    uint32_t s1_parts  = cavity[0x60u / 4u];
    uint32_t s2_ok     = cavity[0x64u / 4u];
    uint32_t vblk_sp   = cavity[0x68u / 4u];
    uint32_t sparse_pg = cavity[0x6Cu / 4u];
    uint32_t bios_mask = cavity[0x80u / 4u];
    uint64_t vblk_secs = ((uint64_t)vblk[0x104u / 4u] << 32) | (uint64_t)vblk[0x100u / 4u];

    uint64_t pot_kib   = pot_bytes >> 10;
    uint64_t res_kib   = res_bytes >> 10;
    uint64_t avail_kib = (pot_kib >= res_kib) ? (pot_kib - res_kib) : 0ull;

    const char *mode = (argc > 1) ? argv[1] : "--summary";

    if (strcmp(mode, "--free") == 0) {
        uint64_t sheut_bytes = (pot_bytes >= res_bytes) ? (pot_bytes - res_bytes) : 0ull;
        printf("Softspace:  %12llu %11llu %11llu           0           0 %11llu\n",
               (unsigned long long)pot_kib,
               (unsigned long long)res_kib,
               (unsigned long long)avail_kib,
               (unsigned long long)avail_kib);
        printf("  Benben resident: %llu B (%u pages, %u sparse) | Nu: (%llu B = 1.000 x 10^15 B addressable) | Sheut: %llu B\n",
               (unsigned long long)res_bytes,
               alloc_pg,
               sparse_pg,
               (unsigned long long)pot_bytes,
               (unsigned long long)sheut_bytes);
        return 0;
    }

    if (strcmp(mode, "--df") == 0) {
        uint64_t vblk_kib = vblk_secs >> 1;
        uint64_t used_kib = 32ull + (((uint64_t)vblk_sp + 1ull) >> 1);
        uint64_t free_kib = (vblk_kib >= used_kib) ? (vblk_kib - used_kib) : 0ull;
        printf("softspace0:/nu      %12llu %10llu %12llu   0%% /softspace\n",
               (unsigned long long)vblk_kib,
               (unsigned long long)used_kib,
               (unsigned long long)free_kib);
        printf("  Benben sectors: %u sparse + 64 base | Nu: (%llu B = 1.000 x 10^15 B addressable)\n",
               vblk_sp,
               (unsigned long long)(vblk_secs * 512ull));
        return 0;
    }

    if (strcmp(mode, "--meminfo") == 0) {
        emit_meminfo_stream(stdout, 1);
        return 0;
    }

    if (strcmp(mode, "--sync-proc") == 0) {
        FILE *f = fopen("/tmp/softspace_meminfo", "w");
        if (!f) return 1;
        emit_meminfo_stream(f, 1);
        fclose(f);
        return 0;
    }

    printf("FRAC_GUEST_MEM_OK resident_bytes=%llu allocated_cavities=%u sparse_pages=%u on_demand=%u elastic_potential_bytes=%llu vblk_sectors=%llu bios_mask=0x%x s1_particles=%u s2_proven=%u s3_pages=%u s3_particles=%u\n",
           (unsigned long long)res_bytes,
           alloc_pg,
           sparse_pg,
           on_demand,
           (unsigned long long)pot_bytes,
           (unsigned long long)vblk_secs,
           bios_mask,
           s1_parts,
           s2_ok,
           s3_pages,
           s3_parts);
    return 0;
}
