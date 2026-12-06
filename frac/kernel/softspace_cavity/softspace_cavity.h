/* SPDX-License-Identifier: MIT OR GPL-2.0-only */
/*
 * softspace_cavity.h — Linux Kernel & UAPI Definitions for Softspace Cavities
 *                      (`draft-lmtlssss-softspace-00` for frac: Ho Krater e Monas)
 */

#ifndef _UAPI_LINUX_SOFTSPACE_CAVITY_H
#define _UAPI_LINUX_SOFTSPACE_CAVITY_H

#ifdef __KERNEL__
#include <linux/types.h>
#include <linux/ioctl.h>
#else
#include <stdint.h>
#include <sys/ioctl.h>
typedef uint8_t  __u8;
typedef uint16_t __u16;
typedef uint32_t __u32;
typedef uint64_t __u64;
#endif

#define SOFTSPACE_HILBERT_SITES           4096U
#define SOFTSPACE_PAGE_BYTES              4096U
#define SOFTSPACE_CAVITY_RAM_BYTES        (SOFTSPACE_HILBERT_SITES * SOFTSPACE_PAGE_BYTES)
#define SOFTSPACE_PARTICLES_PER_PAGE      592U
#define SOFTSPACE_ELASTIC_POTENTIAL_BYTES 1000000000000000ULL /* 1.000 x 10^15 B addressable Nu lattice */
#define SOFTSPACE_ELASTIC_POTENTIAL_PAGES (SOFTSPACE_ELASTIC_POTENTIAL_BYTES / SOFTSPACE_PAGE_BYTES)
#define VIRTIO_ID_SOFTSPACE               0x5353U

#define SOFTSPACE_MMIO_MAGIC              0x4B484554U /* "KHET" */
#define SOFTSPACE_IOC_MAGIC               'S'

struct softspace_hilbert_coord {
	__u16 ordinal;
	__u8  xyz[3];
	__u8  vessel_d12;
	__u16 reserved;
};

struct softspace_cavity_info {
	__u32 abi_version;
	__u32 hilbert_sites;
	__u32 page_bytes;
	__u32 dirty_overlay_pages;
	__u64 elastic_potential_bytes; /* 1,000,000,000,000,000 B reference Nu ceiling */
	__u64 resident_bytes;          /* Physically resident Khet cavity bytes */
	__u64 allocated_cavities;      /* Physically materialized 4 KiB cavity pages */
	__u32 stage3_active_particles; /* BIOS Stage 3 settled Ib/Ka standing-wave particles */
	__u32 bios_stage_mask;         /* 0x7 = SATURATE | PROVE | SETTLE complete */
	__u64 interior_bijective_steps;
	__u64 boundary_erased_bits;
	__u64 chain_height;
	__u8  merkle_root[32];
	__u8  httpc02_sync_root[32];
};

struct softspace_overlay_op {
	__u32 flags;
	__u32 dirty_pages_affected;
	__u64 residual_byte_delta;
	__u8  merkle_root[32];
};

#define SOFTSPACE_IOC_GET_INFO          _IOR(SOFTSPACE_IOC_MAGIC, 0x01, struct softspace_cavity_info)
#define SOFTSPACE_IOC_SEAL_CHECKPOINT   _IOWR(SOFTSPACE_IOC_MAGIC, 0x02, struct softspace_overlay_op)
#define SOFTSPACE_IOC_BEGIN_OVERLAY     _IO(SOFTSPACE_IOC_MAGIC, 0x03)
#define SOFTSPACE_IOC_UNCOMPUTE_RESTORE _IOR(SOFTSPACE_IOC_MAGIC, 0x04, struct softspace_overlay_op)
#define SOFTSPACE_IOC_HILBERT_MAP       _IOWR(SOFTSPACE_IOC_MAGIC, 0x05, struct softspace_hilbert_coord)

/* Skilling (2004) 3D Hilbert Bijection on 16x16x16 Cube (Kernel & Userspace) */
static inline void softspace_hilbert_ord_to_xyz(__u16 ordinal, __u8 xyz[3])
{
	__u32 h = ordinal & 0xFFFU;
	__u32 g = h ^ (h >> 1U);
	__u32 x[3] = { 0U, 0U, 0U };
	__u32 bit, q, p, t;
	int i;

	for (bit = 0U; bit < 4U; ++bit) {
		x[0] |= ((g >> (3U * bit + 2U)) & 1U) << bit;
		x[1] |= ((g >> (3U * bit + 1U)) & 1U) << bit;
		x[2] |= ((g >> (3U * bit + 0U)) & 1U) << bit;
	}
	for (q = 2U; q < 16U; q <<= 1U) {
		p = q - 1U;
		for (i = 2; i >= 0; --i) {
			if (x[i] & q) {
				x[0] ^= p;
			} else {
				t = (x[0] ^ x[i]) & p;
				x[0] ^= t;
				x[i] ^= t;
			}
		}
	}
	xyz[0] = (__u8)(x[0] & 0xFU);
	xyz[1] = (__u8)(x[1] & 0xFU);
	xyz[2] = (__u8)(x[2] & 0xFU);
}

static inline __u16 softspace_hilbert_xyz_to_ord(const __u8 xyz[3])
{
	__u32 x[3] = { xyz[0] & 0xFU, xyz[1] & 0xFU, xyz[2] & 0xFU };
	__u32 q, p, t, bit, g = 0U, h;
	int i;

	for (q = 8U; q > 1U; q >>= 1U) {
		p = q - 1U;
		for (i = 0; i < 3; ++i) {
			if (x[i] & q) {
				x[0] ^= p;
			} else {
				t = (x[0] ^ x[i]) & p;
				x[0] ^= t;
				x[i] ^= t;
			}
		}
	}
	for (bit = 0U; bit < 4U; ++bit) {
		g |= ((x[0] >> bit) & 1U) << (3U * bit + 2U);
		g |= ((x[1] >> bit) & 1U) << (3U * bit + 1U);
		g |= ((x[2] >> bit) & 1U) << (3U * bit + 0U);
	}
	h = g;
	h ^= (h >> 1U);
	h ^= (h >> 2U);
	h ^= (h >> 4U);
	h ^= (h >> 8U);
	return (__u16)(h & 0xFFFU);
}

#endif /* _UAPI_LINUX_SOFTSPACE_CAVITY_H */
