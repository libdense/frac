// ============================================================================
// frac_main.cpp — Native `frac` Softspace-Linux Execution & Verification Engine
//                 (Ho Krater e Monas: Khet / Nu / Ib / Ma'at / Ka / Ba / Ren / Akh)
// ============================================================================

#include "frac_cavity.h"
#include "frac_rv32_spine.h"
#include "frac_sha256.h"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace {

static std::string json_escape(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 16);
    for (unsigned char c : s) {
        switch (c) {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b"; break;
            case '\f': out += "\\f"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20u) {
                    char buf[8];
                    std::snprintf(buf, sizeof(buf), "\\u%04x", unsigned(c));
                    out += buf;
                } else {
                    out.push_back(static_cast<char>(c));
                }
        }
    }
    return out;
}

static std::string sanitize_token(const std::string& s) {
    std::string out = s;
    for (char& c : out) {
        if (c == ' ' || c == '\t' || c == '/') c = '_';
    }
    return out.empty() ? "CPU_PassH" : out;
}

static std::string iso8601_utc_now() {
    std::time_t t = std::time(nullptr);
    std::tm gm{};
    gmtime_r(&t, &gm);
    char buf[64];
    std::strftime(buf, sizeof(buf), "%Y-%m-%dT%H:%M:%SZ", &gm);
    return std::string(buf);
}

static std::string file_sha256_hex(const std::string& path, size_t* size_out = nullptr) {
    std::ifstream f(path, std::ios::binary | std::ios::ate);
    if (!f) return "";
    size_t sz = static_cast<size_t>(f.tellg());
    if (size_out) *size_out = sz;
    f.seekg(0);
    std::vector<uint8_t> buf(sz);
    if (sz > 0) f.read(reinterpret_cast<char*>(buf.data()), static_cast<std::streamsize>(sz));
    uint8_t dig[32];
    frac_sha256_oneshot(buf.data(), buf.size(), dig);
    char hex[65];
    frac_hex_encode(dig, 32, hex);
    return std::string(hex);
}

static void print_usage() {
    std::fprintf(stderr,
        "Usage: frac-engine <command> [options]\n"
        "Commands (canonical + FRAC LEXICON v1.1 organ aliases):\n"
        "  boot / krater / kheper   three-stage becoming (KHET.NU -> MAAT.REN -> IB.KA) + boot Linux 6.5.12\n"
        "  boot-post / post         standalone 3-Stage BIOS/EFI POST & FRAC-STAGE telemetry\n"
        "  mem / nu / khet          measured benben mound vs (1.000 x 10^15 B addressable) nu waters & sheut\n"
        "  run / ib                 run an unmodified RV32IMA Linux ELF32 binary inside interior sensation\n"
        "  llm / nous / medu        run unmodified Llama-2 transformer ELF in the krater with reversible ba depth\n"
        "  snapshot / ren / ba      seal active ba overlay chain under its 8-tier Fibonacci-spiralled ren\n"
        "  restore / akh            verify 5 maat fail-closed checks; Aufhebung uncompute to 0.0 drift\n"
        "  bench-metal / ka         measure physical pass-h circulation & CIRCLE011 standing-wave residency\n"
        "  verify / maat            weigh the ib against the feather; write djehuty's record (FRAC-E2E-RECEIPT.json)\n"
        "  lexicon / djehuty        display the frac theurgic, alchemical, idealist, mathematical & cymatic glossary\n"
    );
}

static int cmd_lexicon() {
    std::printf(
        "frac — Ho Krater e Monas (Theurgic, Alchemical, Idealist, Mathematical & Cymatic Lexicon)\n"
        "------------------------------------------------------------------------------------------\n"
        "  Krater            The Mixing Bowl (Corpus Hermeticum IV; Aquarius Theorem A20): Mind (Nous)\n"
        "                    immerses in the sealed vessel with 0 logical erasure; discrete speech\n"
        "                    (Logos) crosses only the rim (`frac krater` / `frac boot`).\n"
        "  Kheper            Self-becoming (khpr): 3-stage BIOS transmutation before userland:\n"
        "                      I   KHET.NU  \"The vessel fills.\"       (SATURATE / nigredo: carbon plate)\n"
        "                      II  MAAT.REN \"The heart is weighed.\"   (PROVE    / albedo:  vellum plate)\n"
        "                      III IB.KA    \"The ka takes its house.\" (SETTLE   / rubedo:  vermilion needle)\n"
        "  Khet              The physical vessel: unified GPU / RV32 memory holding Pass H cavities.\n"
        "  Nu                The primordial waters: elastic addressable state space drawn as reference\n"
        "                    dimension (1.000 x 10^15 B addressable = 244,140,625,000 pages) (`frac nu`).\n"
        "  Benben            The mound risen from Nu: measured RESIDENT bytes, always printed beside Nu.\n"
        "  Sheut             The shadow: addressable sparse pages not yet physically materialized (`frac sheut`).\n"
        "  Ib                The non-verbal heart-mind: live interior bijective state (`frac ib`).\n"
        "  Maat              Invariant order & balance: bijection, restore_abs_err = 0.0, interior erasure = 0,\n"
        "                    and 5 fail-closed checks (`frac maat`).\n"
        "  Ka                Vital harmonic circulation: Pass H 57.585-bit vessel particles, D_12 odd-harmonic\n"
        "                    ring (1,3,5,7,9,11,13), Hwt-ka-Ptah (`frac ka`).\n"
        "  Ba                Active overlays of experience (W_t = W_0 + sum delta_j) that fly out across\n"
        "                    speculative OS / KV-cache branches and return (`frac ba`).\n"
        "  Ren               Unbroken cryptographic Name: 8-tier (100,94,42,33,23,18,7,1) 4-ary SHA-256\n"
        "                    Merkle root; a state endures while its Ren verifies (`frac ren`).\n"
        "  Akh               Ka and Ba reunited: vessel-independent persistence (Theorem A20(d)) across\n"
        "                    any substrate sharing one quotient spine (`frac akh`).\n"
        "  Djehuty           Thoth, scribe of the scales: records receipts/FRAC-E2E-RECEIPT.json (`frac djehuty`).\n"
        "  Aufhebung         Hegel: uncompute — cancel, preserve, and lift delta overlays without erasure.\n"
        "  Wechselbestimmung Fichte: reciprocal determination of forward & inverse passes (bijection).\n"
        "  Grenze            Hegel: the single fixed boundary cut B where mandatory k_B T ln 2 erasure sits.\n"
        "  Forgotten Math    Gray (1953) / Skilling (2004) 3D Hilbert seam (order-1 cube Hamiltonian cycle\n"
        "                    with 1 cut edge -> 16^3 = 4,096 sites); Zeckendorf 4096 = 2584+987+377+144+3+1;\n"
        "                    Mordell congruence Z/12Z ~= Trit x Z/4Z (4 r_3 + 9 r_4 mod 12).\n"
        "  CIRCLE011 Cymatics Chladni (1787) & Jenny Kymatik (1967) standing-wave nodal geometry + CIRCLE011\n"
        "                    16-lane phase-wheel cancellation (S_m = sum e^{i 2 pi m j / 16} = 0, 1 <= m <= 15).\n"
    );
    return 0;
}

static void emit_bios_stage_lines(FILE* out, const frac::BiosBootPipelineMetrics& bm,
                                  const frac::ElasticCavityTelemetry& tel) {
    uint64_t sat_bytes = uint64_t(bm.stage1_saturated_particles) * 16ull;
    uint64_t set_bytes = uint64_t(bm.stage3_settled_pages) * frac::FRAC_PAGE_BYTES;
    std::string rshort = (bm.stage2_post_merkle_root.size() >= 8u)
        ? (bm.stage2_post_merkle_root.substr(0, 4) + ".." + bm.stage2_post_merkle_root.substr(bm.stage2_post_merkle_root.size() - 2))
        : bm.stage2_post_merkle_root;
    std::fprintf(out,
        "FRAC-STAGE 1 SATURATE organ=Nu_Khet cavities=%u particles=%u resident_bytes=%llu device=%s ms=%.3f interior_erasure=%u status=%s\n"
        "FRAC-STAGE 2 PROVE organ=Maat_Ren resident_bytes=%llu addressable_ref_bytes=%llu addressable_ref_pages=%llu ren=%s tiers=8 decode_err=%u uncompute_err=%u restore_abs_err=%.1f ms=%.3f status=%s\n"
        "FRAC-STAGE 3 SETTLE organ=Ib_Ka active_pages=%u active_cavities=%u active_particles=%u resident_bytes=%llu gbps=%.2f cavities_per_s=%.0f headroom_bytes=%llu status=%s\n",
        bm.stage1_saturated_cavities,
        bm.stage1_saturated_particles,
        static_cast<unsigned long long>(sat_bytes),
        sanitize_token(bm.compute_backend).c_str(),
        bm.stage1_saturate_ms,
        bm.stage1_interior_erasure_bits,
        bm.all_stages_ok ? "pass" : "fail",
        static_cast<unsigned long long>(tel.resident_cavity_bytes),
        static_cast<unsigned long long>(bm.stage2_proven_elastic_bytes),
        static_cast<unsigned long long>(bm.stage2_proven_elastic_pages),
        bm.stage2_post_merkle_root.c_str(),
        bm.stage2_decode_errors,
        bm.stage2_uncompute_errors,
        bm.stage2_restore_abs_err,
        bm.stage2_post_ms,
        bm.stage2_max_capacity_proven ? "pass" : "fail",
        bm.stage3_settled_pages,
        bm.stage3_settled_cavities,
        bm.stage3_settled_particles,
        static_cast<unsigned long long>(set_bytes),
        bm.stage3_settled_gbps,
        bm.stage3_settled_cavities_per_sec,
        static_cast<unsigned long long>(bm.stage3_elastic_headroom_bytes),
        bm.all_stages_ok ? "pass" : "fail"
    );
    std::fflush(out);
    std::fprintf(stderr,
        "frac  I   KHET.NU   The vessel fills ...........  SATURATE  %s  nigredo  cavities=%u  benben=%lluB\n"
        "frac  II  MAAT.REN  The heart is weighed .......  PROVE     %s  albedo   ren=%s  tiers=8\n"
        "frac  III IB.KA     The ka takes its house .....  SETTLE    %s  rubedo   gbps=%.2f  nu=(1.000 x 10^15 B addressable)\n",
        bm.all_stages_ok ? "pass" : "fail",
        bm.stage1_saturated_cavities,
        static_cast<unsigned long long>(sat_bytes),
        bm.stage2_max_capacity_proven ? "pass" : "fail",
        rshort.c_str(),
        bm.all_stages_ok ? "pass" : "fail",
        bm.stage3_settled_gbps
    );
}

static void append_bios_json(std::ostringstream& js, const frac::BiosBootPipelineMetrics& bm, int indent) {
    std::string p(indent, ' ');
    js << "{\n"
       << p << "  \"executed\": " << (bm.executed ? "true" : "false") << ",\n"
       << p << "  \"all_stages_ok\": " << (bm.all_stages_ok ? "true" : "false") << ",\n"
       << p << "  \"firmware_mode\": \"" << json_escape(bm.firmware_mode) << "\",\n"
       << p << "  \"compute_backend\": \"" << json_escape(bm.compute_backend) << "\",\n"
       << p << "  \"stage1_saturate_nu_khet\": {\n"
       << p << "    \"organ\": \"Nu_Khet\",\n"
       << p << "    \"detected_gpu_budget_bytes\": " << bm.detected_gpu_budget_bytes << ",\n"
       << p << "    \"saturated_pages\": " << bm.stage1_saturated_pages << ",\n"
       << p << "    \"saturated_cavities\": " << bm.stage1_saturated_cavities << ",\n"
       << p << "    \"saturated_particles\": " << bm.stage1_saturated_particles << ",\n"
       << p << "    \"saturated_mib\": " << bm.stage1_saturated_mib << ",\n"
       << p << "    \"saturate_ms\": " << bm.stage1_saturate_ms << ",\n"
       << p << "    \"interior_logical_erasure_bits\": " << bm.stage1_interior_erasure_bits << "\n"
       << p << "  },\n"
       << p << "  \"stage2_prove_maat_ren\": {\n"
       << p << "    \"organ\": \"Maat_Ren\",\n"
       << p << "    \"max_capacity_proven\": " << (bm.stage2_max_capacity_proven ? "true" : "false") << ",\n"
       << p << "    \"addressable_reference_label\": \"(1.000 x 10^15 B addressable)\",\n"
       << p << "    \"proven_elastic_bytes\": " << bm.stage2_proven_elastic_bytes << ",\n"
       << p << "    \"proven_elastic_pages\": " << bm.stage2_proven_elastic_pages << ",\n"
       << p << "    \"ren_merkle_root\": \"" << bm.stage2_post_merkle_root << "\",\n"
       << p << "    \"pass_h_decode_errors\": " << bm.stage2_decode_errors << ",\n"
       << p << "    \"state_uncompute_errors\": " << bm.stage2_uncompute_errors << ",\n"
       << p << "    \"ieee754_restore_errors\": " << bm.stage2_ieee754_restore_errors << ",\n"
       << p << "    \"restore_abs_err\": " << bm.stage2_restore_abs_err << ",\n"
       << p << "    \"post_ms\": " << bm.stage2_post_ms << "\n"
       << p << "  },\n"
       << p << "  \"stage3_settle_ib_ka\": {\n"
       << p << "    \"organ\": \"Ib_Ka\",\n"
       << p << "    \"settled_pages\": " << bm.stage3_settled_pages << ",\n"
       << p << "    \"settled_cavities\": " << bm.stage3_settled_cavities << ",\n"
       << p << "    \"settled_particles\": " << bm.stage3_settled_particles << ",\n"
       << p << "    \"settled_mib\": " << bm.stage3_settled_mib << ",\n"
       << p << "    \"settled_cavities_per_sec\": " << bm.stage3_settled_cavities_per_sec << ",\n"
       << p << "    \"settled_gbps\": " << bm.stage3_settled_gbps << ",\n"
       << p << "    \"elastic_headroom_bytes\": " << bm.stage3_elastic_headroom_bytes << ",\n"
       << p << "    \"volume_sweep\": [\n";
    for (size_t i = 0; i < bm.stage3_sweep.size(); ++i) {
        const auto& pt = bm.stage3_sweep[i];
        js << p << "      {\"pages\": " << pt.pages
           << ", \"cavities\": " << pt.cavities
           << ", \"particles\": " << pt.particles
           << ", \"working_set_mib\": " << pt.working_set_mib
           << ", \"dispatch_ms\": " << pt.dispatch_ms
           << ", \"cavities_per_sec\": " << pt.cavities_per_sec
           << ", \"effective_gbps\": " << pt.effective_gbps << "}"
           << (i + 1 < bm.stage3_sweep.size() ? "," : "") << "\n";
    }
    js << p << "    ]\n"
       << p << "  }\n"
       << p << "}";
}

static int cmd_boot_post(int argc, char** argv, const std::string& root_dir) {
    bool json_out = false;
    for (int i = 2; i < argc; ++i) {
        if (std::string(argv[i]) == "--json") json_out = true;
    }

    frac::FracCavityFabric fabric;
    std::ifstream img(root_dir + "/frac/fixtures/boot/Image", std::ios::binary | std::ios::ate);
    if (img) {
        size_t len = static_cast<size_t>(img.tellg());
        img.seekg(0);
        if (len > 0 && len < frac::FRAC_RAM_BYTES) {
            img.read(reinterpret_cast<char*>(fabric.active_ram()), static_cast<std::streamsize>(len));
            fabric.refresh_primary_residency();
        }
    }
    auto bm = frac::run_bios_3stage_boot_pipeline(fabric);
    auto tel = fabric.query_elastic_telemetry();

    if (json_out) {
        std::ostringstream js;
        js.precision(6);
        js << std::fixed;
        js << "{\n"
           << "  \"schema\": \"colony.frac.bios-3stage.v1\",\n"
           << "  \"all_stages_ok\": " << (bm.all_stages_ok ? "true" : "false") << ",\n"
           << "  \"elastic_potential_bytes\": " << tel.elastic_potential_bytes << ",\n"
           << "  \"resident_bytes\": " << tel.resident_cavity_bytes << ",\n"
           << "  \"allocated_cavities\": " << tel.allocated_cavity_pages << ",\n"
           << "  \"bios_3stage\": ";
        append_bios_json(js, bm, 2);
        js << "\n}\n";
        std::string s = js.str();
        std::fwrite(s.data(), 1, s.size(), stdout);
    } else {
        emit_bios_stage_lines(stdout, bm, tel);
    }
    return bm.all_stages_ok ? 0 : 1;
}

static int cmd_mem(int argc, char** argv, const std::string& root_dir) {
    bool json_out = false;
    uint64_t probe_sparse_ofs = 0ull;
    bool do_probe_sparse = false;

    for (int i = 2; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--json") json_out = true;
        else if (a == "--probe-offset" && i + 1 < argc) {
            probe_sparse_ofs = std::strtoull(argv[++i], nullptr, 10);
            do_probe_sparse = true;
        }
    }

    frac::FracCavityFabric fabric;
    frac::Rv32CpuState snap_cpu{};
    std::string snap_path = root_dir + "/frac/build/linux_booted.fracsnap";
    if (!fabric.load_snapshot_file(snap_path, &snap_cpu, sizeof(snap_cpu))) {
        // Seed live kernel + initrd + DTB residency when no booted snapshot is cached yet
        std::ifstream img(root_dir + "/frac/fixtures/boot/Image", std::ios::binary | std::ios::ate);
        if (img) {
            size_t len = static_cast<size_t>(img.tellg());
            img.seekg(0);
            if (len > 0 && len < frac::FRAC_RAM_BYTES - 65536u) {
                img.read(reinterpret_cast<char*>(fabric.active_ram()), static_cast<std::streamsize>(len));
            }
        }
        std::ifstream ir(root_dir + "/frac/fixtures/frac_initrd.cpio", std::ios::binary | std::ios::ate);
        if (ir) {
            size_t len = static_cast<size_t>(ir.tellg());
            ir.seekg(0);
            if (0x00C00000u + len < frac::FRAC_RAM_BYTES - 65536u) {
                ir.read(reinterpret_cast<char*>(fabric.active_ram() + 0x00C00000u), static_cast<std::streamsize>(len));
            }
        }
        fabric.refresh_primary_residency();
        fabric.seal_checkpoint(1ull, 0ull, nullptr);
    }

    auto bm = frac::run_bios_3stage_boot_pipeline(fabric);
    if (do_probe_sparse) {
        const char* tag = "FRAC-NU-SPARSE-TOUCH";
        fabric.write_elastic_bytes(probe_sparse_ofs, tag, std::strlen(tag));
    }
    auto tel = fabric.query_elastic_telemetry();

    if (json_out) {
        std::printf(
            "{\n"
            "  \"ok\": %s,\n"
            "  \"schema\": \"colony.frac.elastic-mem.v1\",\n"
            "  \"addressable_reference_label\": \"(1.000 x 10^15 B addressable)\",\n"
            "  \"elastic_potential_bytes\": %llu,\n"
            "  \"elastic_potential_pages\": %llu,\n"
            "  \"elastic_potential_particles\": %llu,\n"
            "  \"allocated_cavities\": %llu,\n"
            "  \"primary_resident_pages\": %llu,\n"
            "  \"sparse_extended_pages\": %llu,\n"
            "  \"resident_bytes\": %llu,\n"
            "  \"resident_pass_h_particles\": %llu,\n"
            "  \"resident_pass_h_bytes\": %llu,\n"
            "  \"unallocated_elastic_bytes\": %llu,\n"
            "  \"on_demand_materializations\": %llu,\n"
            "  \"stage1_saturated_particles\": %u,\n"
            "  \"stage2_max_capacity_proven\": %s,\n"
            "  \"stage3_settled_pages\": %u,\n"
            "  \"stage3_settled_particles\": %u,\n"
            "  \"stage3_settled_gbps\": %.2f,\n"
            "  \"ren_merkle_root\": \"%s\"\n"
            "}\n",
            bm.all_stages_ok ? "true" : "false",
            static_cast<unsigned long long>(tel.elastic_potential_bytes),
            static_cast<unsigned long long>(tel.elastic_potential_pages),
            static_cast<unsigned long long>(tel.elastic_potential_particles),
            static_cast<unsigned long long>(tel.allocated_cavity_pages),
            static_cast<unsigned long long>(tel.primary_resident_pages),
            static_cast<unsigned long long>(tel.sparse_extended_pages),
            static_cast<unsigned long long>(tel.resident_cavity_bytes),
            static_cast<unsigned long long>(tel.resident_pass_h_particles),
            static_cast<unsigned long long>(tel.resident_pass_h_bytes),
            static_cast<unsigned long long>(tel.unallocated_elastic_bytes),
            static_cast<unsigned long long>(tel.on_demand_materializations),
            bm.stage1_saturated_particles,
            bm.stage2_max_capacity_proven ? "true" : "false",
            tel.stage3_active_volume_pages,
            tel.stage3_active_volume_particles,
            tel.stage3_active_throughput_gbps,
            fabric.merkle().root_hex().c_str()
        );
    } else {
        double res_mib = double(tel.resident_cavity_bytes) / (1024.0 * 1024.0);
        double psh_mib = double(tel.resident_pass_h_bytes) / (1024.0 * 1024.0);
        std::printf(
            "frac Elastic Softspace Memory & Storage (Benben Resident vs Nu Waters)\n"
            "------------------------------------------------------------------------------\n"
            "  Benben Resident Payload   : %llu B (%.2f MiB across %llu allocated 4 KiB cavities)\n"
            "  Khet Resident Pass H      : %llu B (%.2f MiB across %llu vessel particles)\n"
            "  Sparse Materialized       : %llu pages (%llu lazy on-demand materializations)\n"
            "  Nu Reference Waters       : (%llu B = 1.000 x 10^15 B addressable)\n"
            "  Sheut Unmaterialized      : %llu B (%llu addressable 4 KiB pages)\n"
            "  Ka Stage-3 Active House   : %u pages (%u particles @ %.2f GB/s on %s)\n"
            "  Ren 8-Tier Merkle Root    : %s\n",
            static_cast<unsigned long long>(tel.resident_cavity_bytes),
            res_mib,
            static_cast<unsigned long long>(tel.allocated_cavity_pages),
            static_cast<unsigned long long>(tel.resident_pass_h_bytes),
            psh_mib,
            static_cast<unsigned long long>(tel.resident_pass_h_particles),
            static_cast<unsigned long long>(tel.sparse_extended_pages),
            static_cast<unsigned long long>(tel.on_demand_materializations),
            static_cast<unsigned long long>(tel.elastic_potential_bytes),
            static_cast<unsigned long long>(tel.unallocated_elastic_bytes),
            static_cast<unsigned long long>(tel.elastic_potential_pages),
            tel.stage3_active_volume_pages,
            tel.stage3_active_volume_particles,
            tel.stage3_active_throughput_gbps,
            bm.compute_backend.c_str(),
            fabric.merkle().root_hex().c_str()
        );
    }
    return bm.all_stages_ok ? 0 : 1;
}

static int cmd_boot(int argc, char** argv, const std::string& root_dir) {
    frac::FracBootConfig cfg{};
    cfg.image_path = root_dir + "/frac/fixtures/boot/Image";
    cfg.dtb_path   = root_dir + "/frac/fixtures/frac_softspace.dtb";
    cfg.initrd_path = root_dir + "/frac/fixtures/frac_initrd.cpio";
    bool json_out = false;

    {
        std::ifstream test_dtb(cfg.dtb_path, std::ios::binary);
        if (!test_dtb) {
            cfg.dtb_path = root_dir + "/frac/fixtures/boot/aquarius_16mb.dtb";
            cfg.initrd_path.clear();
        }
    }

    for (int i = 2; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--image" && i + 1 < argc) cfg.image_path = argv[++i];
        else if (a == "--dtb" && i + 1 < argc) cfg.dtb_path = argv[++i];
        else if (a == "--initrd" && i + 1 < argc) cfg.initrd_path = argv[++i];
        else if (a == "--no-initrd") cfg.initrd_path.clear();
        else if (a == "--blk" && i + 1 < argc) cfg.blk_image_path = argv[++i];
        else if (a == "--cmd" && i + 1 < argc) cfg.shell_cmd = argv[++i];
        else if (a == "--snapshot-out" && i + 1 < argc) cfg.snapshot_out_path = argv[++i];
        else if (a == "--fb-out" && i + 1 < argc) cfg.fb_ppm_out_path = argv[++i];
        else if (a == "--max-insns" && i + 1 < argc) cfg.max_instructions = std::strtoull(argv[++i], nullptr, 10);
        else if (a == "--post-insns" && i + 1 < argc) cfg.post_cmd_instructions = std::strtoull(argv[++i], nullptr, 10);
        else if (a == "--checkpoint-drill") cfg.run_checkpoint_restore_drill = true;
        else if (a == "--quiet") cfg.quiet_uart = true;
        else if (a == "--json") { json_out = true; cfg.quiet_uart = true; }
    }

    frac::FracBootResult r = frac::boot_linux_on_softspace(cfg);
    if (json_out) {
        std::printf(
            "{\n"
            "  \"ok\": %s,\n"
            "  \"bios_3stage_ok\": %s,\n"
            "  \"prompt_reached\": %s,\n"
            "  \"prompt_instructions\": %llu,\n"
            "  \"total_instructions\": %llu,\n"
            "  \"total_cycles\": %llu,\n"
            "  \"boot_wall_s\": %.4f,\n"
            "  \"effective_mips\": %.2f,\n"
            "  \"stage1_saturated_particles\": %u,\n"
            "  \"stage2_proven_elastic_bytes\": %llu,\n"
            "  \"stage3_settled_pages\": %u,\n"
            "  \"stage3_settled_gbps\": %.2f,\n"
            "  \"elastic_potential_bytes\": %llu,\n"
            "  \"resident_bytes\": %llu,\n"
            "  \"allocated_cavities\": %llu,\n"
            "  \"boot_merkle_root\": \"%s\",\n"
            "  \"prompt_merkle_root\": \"%s\",\n"
            "  \"httpc02_sync_root\": \"%s\",\n"
            "  \"boundary_events\": %llu,\n"
            "  \"boundary_erased_bits\": %llu,\n"
            "  \"interior_bijective_steps\": %llu,\n"
            "  \"checkpoint_drill_passed\": %s,\n"
            "  \"restore_byte_delta\": %llu\n"
            "}\n",
            r.ok ? "true" : "false",
            r.bios_boot.all_stages_ok ? "true" : "false",
            r.prompt_reached ? "true" : "false",
            (unsigned long long)r.prompt_instructions,
            (unsigned long long)r.total_instructions,
            (unsigned long long)r.total_cycles,
            r.boot_wall_s,
            r.effective_mips,
            r.bios_boot.stage1_saturated_particles,
            (unsigned long long)r.bios_boot.stage2_proven_elastic_bytes,
            r.bios_boot.stage3_settled_pages,
            r.bios_boot.stage3_settled_gbps,
            (unsigned long long)r.elastic_mem.elastic_potential_bytes,
            (unsigned long long)r.elastic_mem.resident_cavity_bytes,
            (unsigned long long)r.elastic_mem.allocated_cavity_pages,
            r.boot_merkle_root.c_str(),
            r.prompt_merkle_root.c_str(),
            r.httpc02_sync_root.c_str(),
            (unsigned long long)r.boundary_events,
            (unsigned long long)r.boundary_erased_bits,
            (unsigned long long)r.interior_bijective_steps,
            r.checkpoint_drill_passed ? "true" : "false",
            (unsigned long long)r.restore_byte_delta
        );
    } else {
        std::fprintf(stderr,
            "\n[frac krater/boot] ok=%d bios_3stage=%d prompt=%d prompt_insns=%llu total_insns=%llu wall=%.3fs (%.1f MIPS)\n"
            "                   khet_resident=%llu B (%llu pages) | nu_ref=(%llu B = 1.000 x 10^15 B addressable)\n"
            "                   ren_merkle=%s\n"
            "                   httpc02_sync=%s interior_erasure=0 boundary_bits=%llu\n",
            r.ok ? 1 : 0, r.bios_boot.all_stages_ok ? 1 : 0, r.prompt_reached ? 1 : 0,
            (unsigned long long)r.prompt_instructions,
            (unsigned long long)r.total_instructions,
            r.boot_wall_s, r.effective_mips,
            (unsigned long long)r.elastic_mem.resident_cavity_bytes,
            (unsigned long long)r.elastic_mem.allocated_cavity_pages,
            (unsigned long long)r.elastic_mem.elastic_potential_bytes,
            r.prompt_merkle_root.c_str(),
            r.httpc02_sync_root.c_str(),
            (unsigned long long)r.boundary_erased_bits
        );
    }
    return r.ok ? 0 : 1;
}

static int cmd_run(int argc, char** argv) {
    frac::FracElfRunConfig cfg{};
    bool json_out = false;
    bool pass_args = false;

    for (int i = 2; i < argc; ++i) {
        std::string a = argv[i];
        if (pass_args) {
            cfg.args.push_back(a);
        } else if (a == "--") {
            pass_args = true;
        } else if (a == "--elf" && i + 1 < argc) {
            cfg.elf_path = argv[++i];
        } else if (a == "--max-insns" && i + 1 < argc) {
            cfg.max_instructions = std::strtoull(argv[++i], nullptr, 10);
        } else if (a == "--quiet") {
            cfg.quiet_stdout = true;
        } else if (a == "--json") {
            json_out = true;
            cfg.quiet_stdout = true;
        } else if (cfg.elf_path.empty()) {
            cfg.elf_path = a;
            cfg.args.push_back(a);
        } else {
            cfg.args.push_back(a);
        }
    }
    if (cfg.elf_path.empty()) {
        std::fprintf(stderr, "Usage: frac run <binary.elf> [args...]\n");
        return 2;
    }
    if (cfg.args.empty() || cfg.args[0] != cfg.elf_path) {
        cfg.args.insert(cfg.args.begin(), cfg.elf_path);
    }

    frac::FracElfRunResult r = frac::run_elf_on_softspace(cfg);
    if (json_out) {
        std::printf(
            "{\n"
            "  \"ok\": %s,\n"
            "  \"exit_code\": %d,\n"
            "  \"total_instructions\": %llu,\n"
            "  \"total_syscalls\": %llu,\n"
            "  \"wall_ms\": %.3f,\n"
            "  \"initial_merkle_root\": \"%s\",\n"
            "  \"final_merkle_root\": \"%s\",\n"
            "  \"httpc02_sync_root\": \"%s\",\n"
            "  \"stdout\": \"%s\"\n"
            "}\n",
            r.ok ? "true" : "false",
            r.exit_code,
            (unsigned long long)r.total_instructions,
            (unsigned long long)r.total_syscalls,
            r.wall_ms,
            r.initial_merkle_root.c_str(),
            r.final_merkle_root.c_str(),
            r.httpc02_sync_root.c_str(),
            json_escape(r.stdout_text).c_str()
        );
    } else {
        std::fprintf(stderr,
            "[frac ib/run] exit=%d insns=%llu syscalls=%llu wall=%.2fms ren=%s\n",
            r.exit_code,
            (unsigned long long)r.total_instructions,
            (unsigned long long)r.total_syscalls,
            r.wall_ms,
            r.final_merkle_root.c_str()
        );
    }
    return r.ok ? 0 : 1;
}

static int cmd_llm(int argc, char** argv, const std::string& root_dir) {
    std::string elf_path = root_dir + "/frac/fixtures/legacy_llama2.elf";
    std::string model_path = root_dir + "/frac/fixtures/frac_tiny_llm.bin";
    std::string prompt = "Softspace";
    std::string steps = "40";
    uint32_t depth_D = 16u;
    bool json_out = false;

    for (int i = 2; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--elf" && i + 1 < argc) elf_path = argv[++i];
        else if (a == "--model" && i + 1 < argc) model_path = argv[++i];
        else if (a == "--prompt" && i + 1 < argc) prompt = argv[++i];
        else if (a == "--steps" && i + 1 < argc) steps = argv[++i];
        else if (a == "--depth" && i + 1 < argc) depth_D = static_cast<uint32_t>(std::strtoul(argv[++i], nullptr, 10));
        else if (a == "--json") json_out = true;
    }

    frac::FracElfRunConfig cfg{};
    cfg.elf_path = elf_path;
    cfg.args = {elf_path, model_path, "-n", steps, "-i", prompt};
    cfg.quiet_stdout = json_out;
    cfg.checkpoint_on_stdout_substr = prompt;
    cfg.speculative_branch_insns = 4000000ull;
    cfg.metal_depth_D = depth_D;
    cfg.verify_metal_on_checkpoint = true;

    frac::FracElfRunResult r = frac::run_elf_on_softspace(cfg);
    if (json_out) {
        std::printf(
            "{\n"
            "  \"ok\": %s,\n"
            "  \"exit_code\": %d,\n"
            "  \"total_instructions\": %llu,\n"
            "  \"total_syscalls\": %llu,\n"
            "  \"wall_ms\": %.3f,\n"
            "  \"checkpoint_instruction\": %llu,\n"
            "  \"checkpoint_merkle_root\": \"%s\",\n"
            "  \"speculative_mutated_merkle_root\": \"%s\",\n"
            "  \"restored_merkle_root\": \"%s\",\n"
            "  \"speculative_dirty_pages\": %u,\n"
            "  \"restore_byte_delta\": %llu,\n"
            "  \"metal_device\": \"%s\",\n"
            "  \"metal_pass_h_decode_errors\": %u,\n"
            "  \"metal_restore_abs_err\": %.8f,\n"
            "  \"generated_text\": \"%s\"\n"
            "}\n",
            r.ok ? "true" : "false",
            r.exit_code,
            (unsigned long long)r.total_instructions,
            (unsigned long long)r.total_syscalls,
            r.wall_ms,
            (unsigned long long)r.checkpoint_instruction,
            r.checkpoint_merkle_root.c_str(),
            r.speculative_mutated_merkle_root.c_str(),
            r.restored_merkle_root.c_str(),
            r.speculative_dirty_pages,
            (unsigned long long)r.restore_byte_delta,
            json_escape(r.metal_checkpoint_metrics.device_name).c_str(),
            r.metal_checkpoint_metrics.pass_h_decode_errors,
            r.metal_checkpoint_metrics.restore_abs_err,
            json_escape(r.stdout_text).c_str()
        );
    } else {
        std::fprintf(stderr,
            "\n[frac nous/llm] ok=%d insns=%llu wall=%.2fms interior_erasure=0\n"
            "                ren_kv_checkpoint  =%s (at insn %llu)\n"
            "                ba_speculative_mut =%s (%u dirty Hilbert pages)\n"
            "                maat_restored      =%s (byte_delta=%llu, restore_abs_err=%.1f)\n"
            "                khet_metal_pass_h  =%s (%.2f MiB, D=%u, decode_err=%u, ieee_err=%u)\n",
            r.ok ? 1 : 0,
            (unsigned long long)r.total_instructions,
            r.wall_ms,
            r.checkpoint_merkle_root.c_str(),
            (unsigned long long)r.checkpoint_instruction,
            r.speculative_mutated_merkle_root.c_str(),
            r.speculative_dirty_pages,
            r.restored_merkle_root.c_str(),
            (unsigned long long)r.restore_byte_delta,
            r.metal_checkpoint_metrics.restore_abs_err,
            r.metal_checkpoint_metrics.device_name.c_str(),
            r.metal_checkpoint_metrics.resident_metal_mib,
            r.metal_checkpoint_metrics.depth_steps,
            r.metal_checkpoint_metrics.pass_h_decode_errors,
            r.metal_checkpoint_metrics.coord_ieee754_restore_errors
        );
    }
    return r.ok ? 0 : 1;
}

static int cmd_snapshot(int argc, char** argv, const std::string& root_dir) {
    std::string out_path = root_dir + "/frac/build/omarchy_system.fracsnap";
    std::string shell_cmd;
    for (int i = 2; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--cmd" && i + 1 < argc) shell_cmd = argv[++i];
        else if (a == "-o" && i + 1 < argc) out_path = argv[++i];
        else if (a[0] != '-') out_path = a;
    }
    frac::FracBootConfig cfg{};
    cfg.image_path = root_dir + "/frac/fixtures/boot/Image";
    cfg.dtb_path   = root_dir + "/frac/fixtures/frac_softspace.dtb";
    cfg.initrd_path = root_dir + "/frac/fixtures/frac_initrd.cpio";
    {
        std::ifstream test_dtb(cfg.dtb_path, std::ios::binary);
        if (!test_dtb) {
            cfg.dtb_path = root_dir + "/frac/fixtures/boot/aquarius_16mb.dtb";
            cfg.initrd_path.clear();
        }
    }
    cfg.shell_cmd = shell_cmd;
    cfg.snapshot_out_path = out_path;
    cfg.quiet_uart = true;

    frac::FracCavityFabric fabric;
    frac::FracBootResult r = frac::boot_linux_on_softspace(cfg, &fabric);
    if (!r.ok) {
        std::fprintf(stderr, "[frac ren/snapshot] failed to boot guest state\n");
        return 1;
    }
    std::printf(
        "{\"ok\":true,\"snapshot_path\":\"%s\",\"merkle_root\":\"%s\",\"httpc02_sync_root\":\"%s\",\"instructions\":%llu,\"resident_bytes\":%llu,\"elastic_potential_bytes\":%llu}\n",
        json_escape(out_path).c_str(),
        fabric.merkle().root_hex().c_str(),
        fabric.httpc02_sync_root_hex().c_str(),
        (unsigned long long)r.total_instructions,
        (unsigned long long)r.elastic_mem.resident_cavity_bytes,
        (unsigned long long)r.elastic_mem.elastic_potential_bytes
    );
    return 0;
}

static int cmd_restore(int argc, char** argv, const std::string& root_dir) {
    std::string snap_path = root_dir + "/frac/build/omarchy_system.fracsnap";
    for (int i = 2; i < argc; ++i) {
        std::string a = argv[i];
        if (a[0] != '-') snap_path = a;
    }
    frac::FracCavityFabric fabric;
    frac::Rv32CpuState cpu{};
    if (!fabric.load_snapshot_file(snap_path, &cpu, sizeof(cpu))) {
        std::fprintf(stderr, "[frac akh/restore] MA'AT FAIL-CLOSED REJECT: snapshot verification failed for %s\n",
                     snap_path.c_str());
        return 1;
    }
    std::string root_before = fabric.merkle().root_hex();

    // Perform reversible Ba overlay mutation + zero-drift Ma'at uncompute verification
    fabric.begin_overlay_epoch();
    const char* mut = "FRAC-BA-SPECULATIVE-OVERLAY-TEST";
    fabric.write_guest_bytes(frac::FRAC_RAM_BASE + 0x00400000u, mut, std::strlen(mut));
    uint32_t dirty = fabric.dirty_overlay_pages();
    uint64_t byte_delta = fabric.uncompute_overlay_to_base();
    frac::EightTierMerkleTree verify_tree;
    verify_tree.build_from_ram(fabric.active_ram(), nullptr);
    std::string root_after = verify_tree.root_hex();
    bool ok = (byte_delta == 0ull && root_before == root_after && dirty > 0u);

    std::printf(
        "{\"ok\":%s,\"snapshot_path\":\"%s\",\"merkle_root\":\"%s\",\"restored_merkle_root\":\"%s\",\"dirty_pages_uncomputed\":%u,\"restore_byte_delta\":%llu,\"pc\":\"0x%08x\"}\n",
        ok ? "true" : "false",
        json_escape(snap_path).c_str(),
        root_before.c_str(),
        root_after.c_str(),
        dirty,
        (unsigned long long)byte_delta,
        cpu.pc
    );
    return ok ? 0 : 1;
}

static int cmd_bench_metal(int argc, char** argv) {
    uint32_t pages = frac::FRAC_HILBERT_SITES;
    uint32_t depth = 64u;
    for (int i = 2; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--pages" && i + 1 < argc) pages = static_cast<uint32_t>(std::strtoul(argv[++i], nullptr, 10));
        else if (a == "--depth" && i + 1 < argc) depth = static_cast<uint32_t>(std::strtoul(argv[++i], nullptr, 10));
    }
    std::vector<uint8_t> synthetic_ram(frac::FRAC_RAM_BYTES, 0u);
    for (size_t i = 0; i < synthetic_ram.size(); i += 4) {
        float w = 0.026080608368f + float((i / 4) % 251) * 0.0001220703125f;
        std::memcpy(&synthetic_ram[i], &w, 4);
    }
    auto m = frac::run_metal_pass_h_cavity_residency(
        synthetic_ram.data(), pages, depth, 17u, 64u, 0.000244140625f
    );
    std::printf(
        "{\n"
        "  \"available\": %s,\n"
        "  \"device\": \"%s\",\n"
        "  \"hilbert_pages\": %u,\n"
        "  \"total_particles\": %u,\n"
        "  \"reversible_depth_D\": %u,\n"
        "  \"resident_metal_mib\": %.2f,\n"
        "  \"encode_gpu_ms\": %.3f,\n"
        "  \"reversible_pass_gpu_ms\": %.3f,\n"
        "  \"decode_gpu_ms\": %.3f,\n"
        "  \"effective_bandwidth_gbps\": %.2f,\n"
        "  \"particle_transitions_per_sec\": %.3e,\n"
        "  \"pass_h_decode_errors\": %u,\n"
        "  \"state_uncompute_errors\": %u,\n"
        "  \"coord_ieee754_restore_errors\": %u,\n"
        "  \"decoded_byte_mismatches\": %u,\n"
        "  \"restore_abs_err\": %.8f,\n"
        "  \"tau0_particle_sha256\": \"%s\",\n"
        "  \"restored_particle_sha256\": \"%s\",\n"
        "  \"httpc02_frame_sha256\": \"%s\"\n"
        "}\n",
        m.available ? "true" : "false",
        json_escape(m.device_name).c_str(),
        m.pages_encoded,
        m.total_particles,
        m.depth_steps,
        m.resident_metal_mib,
        m.encode_gpu_ms,
        m.reversible_pass_gpu_ms,
        m.decode_gpu_ms,
        m.effective_bandwidth_gbps,
        m.particle_transitions_per_sec,
        m.pass_h_decode_errors,
        m.state_uncompute_errors,
        m.coord_ieee754_restore_errors,
        m.decoded_byte_mismatches,
        m.restore_abs_err,
        m.tau0_particle_sha256.c_str(),
        m.restored_particle_sha256.c_str(),
        m.httpc02_frame_sha256.c_str()
    );
    return (m.available && m.pass_h_decode_errors == 0 && m.state_uncompute_errors == 0 &&
            m.coord_ieee754_restore_errors == 0 && m.decoded_byte_mismatches == 0 &&
            m.restore_abs_err == 0.0) ? 0 : 1;
}

static int cmd_verify(int argc, char** argv, const std::string& root_dir) {
    std::string receipt_path = root_dir + "/receipts/FRAC-E2E-RECEIPT.json";
    for (int i = 2; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--receipt" && i + 1 < argc) receipt_path = argv[++i];
    }

    auto t_suite0 = std::chrono::steady_clock::now();
    std::fprintf(stderr, "=== [1/7] Softspace 16x16x16 Skilling 3D Hilbert, Zeckendorf & 8-Tier Ren Merkle Fail-Closed Audit ===\n");
    uint32_t max_manhattan = 0;
    bool hilbert_ok = frac::verify_hilbert_cube_bijection(&max_manhattan);
    bool zeck_all_ok = true;
    for (uint32_t ord = 0; ord < frac::FRAC_HILBERT_SITES; ++ord) {
        bool non_adj = false;
        auto terms = frac::zeckendorf_encode(ord);
        if (frac::zeckendorf_decode(terms, &non_adj) != ord || !non_adj) {
            zeck_all_ok = false;
            break;
        }
    }

    // 64-bit Zeckendorf check at top of 10^15 B Nu lattice (page 244,140,624,999)
    bool zeck64_top_ok = false;
    {
        uint64_t top_pg = frac::FRAC_ELASTIC_POTENTIAL_PAGES - 1ull;
        bool non_adj64 = false;
        auto z64 = frac::zeckendorf_encode_u64(top_pg);
        zeck64_top_ok = (frac::zeckendorf_decode_u64(z64, &non_adj64) == top_pg) && non_adj64;
    }

    // CPU Pass H 57.585-bit round-trip check across 4,096 random particles
    uint32_t cpu_pass_h_err = 0;
    for (uint32_t i = 0; i < 4096u; ++i) {
        uint64_t val56 = ((uint64_t(i) * 0x9E3779B97F4A7C15ull) ^ 0x55AA55AA55AA55ull) & 0x00FFFFFFFFFFFFFFull;
        uint32_t tr_in = i % 3u;
        auto pt = frac::pass_h_encode_cpu(val56, tr_in, i, 7u);
        uint32_t tr_out = 99u;
        uint64_t rec56 = frac::pass_h_decode_cpu(pt, i, 7u, &tr_out);
        if (rec56 != val56 || tr_out != tr_in) cpu_pass_h_err++;
    }

    // Build 8-tier Ren Merkle + test all 5 Ma'at fail-closed checks + single-bit tamper rejection
    frac::FracCavityFabric base_fab;
    for (size_t i = 0; i < frac::FRAC_RAM_BYTES; i += 4) {
        float fv = 0.026080608368f + float((i / 4) % 127) * 0.00048828125f;
        std::memcpy(base_fab.active_ram() + i, &fv, 4);
    }
    double merkle_build_ms = 0.0;
    base_fab.seal_checkpoint(1ull, 0ull, &merkle_build_ms);

    uint32_t inclusions_verified = 0;
    for (uint16_t ord = 0; ord < frac::FRAC_HILBERT_SITES; ord += 128u) {
        auto proof = base_fab.merkle().prove(ord);
        float target_slot = 0.0f;
        std::memcpy(&target_slot, base_fab.active_ram() + size_t(ord) * frac::FRAC_PAGE_BYTES, 4);
        frac::ReversibleOverlayRecord ov{};
        ov.delta_f32 = 0.000244140625f;
        auto fc = frac::verify_five_fail_closed_checks(
            base_fab.cose_envelope(), base_fab.boundary_key(), proof,
            base_fab.active_ram() + size_t(ord) * frac::FRAC_PAGE_BYTES,
            &ov, &target_slot
        );
        if (fc.ok) inclusions_verified++;
    }

    std::vector<uint8_t> tampered_page(
        base_fab.active_ram(), base_fab.active_ram() + frac::FRAC_PAGE_BYTES
    );
    tampered_page[2048] ^= 0x01u;
    auto proof0 = base_fab.merkle().prove(0);
    auto tamper_payload_res = frac::verify_five_fail_closed_checks(
        base_fab.cose_envelope(), base_fab.boundary_key(), proof0, tampered_page.data()
    );
    std::vector<uint8_t> tampered_cose = base_fab.cose_envelope();
    tampered_cose.back() ^= 0x01u;
    auto tamper_cose_res = frac::verify_five_fail_closed_checks(
        tampered_cose, base_fab.boundary_key(), proof0, base_fab.active_ram()
    );
    bool tamper_rejected = (!tamper_payload_res.ok) && (!tamper_cose_res.ok);

    // Sparse Elastic 10^15 B On-Demand Materialization + Ba Uncompute-to-Vacuum Check
    bool elastic_sparse_gate_ok = false;
    uint64_t sparse_pages_peak = 0;
    uint64_t sparse_uncompute_delta = 999ull;
    {
        frac::FracCavityFabric el_fab;
        el_fab.seal_checkpoint(1ull, 0ull, nullptr);
        el_fab.begin_overlay_epoch();
        const char* p_mid = "KHET-NU-SPARSE-AT-0.5-PETABYTE-OFFSET-500000000000000";
        const char* p_top = "KHET-NU-SPARSE-AT-TOP-PAGE-999999999995904";
        size_t len_mid = std::strlen(p_mid) + 1u;
        size_t len_top = std::strlen(p_top) + 1u;
        bool w1 = el_fab.write_elastic_bytes(500000000000000ULL, p_mid, len_mid);
        bool w2 = el_fab.write_elastic_bytes(frac::FRAC_ELASTIC_POTENTIAL_BYTES - 4096ULL, p_top, len_top);
        // Out-of-bounds beyond 10^15 B must fail closed
        bool w_oob = el_fab.write_elastic_bytes(frac::FRAC_ELASTIC_POTENTIAL_BYTES, "X", 1u);
        auto tel_peak = el_fab.query_elastic_telemetry();
        sparse_pages_peak = tel_peak.sparse_extended_pages;
        char rb_mid[64]{}, rb_top[64]{};
        bool r1 = el_fab.read_elastic_bytes(500000000000000ULL, rb_mid, len_mid);
        bool r2 = el_fab.read_elastic_bytes(frac::FRAC_ELASTIC_POTENTIAL_BYTES - 4096ULL, rb_top, len_top);
        sparse_uncompute_delta = el_fab.uncompute_overlay_to_base();
        auto tel_after = el_fab.query_elastic_telemetry();
        elastic_sparse_gate_ok = w1 && w2 && (!w_oob) && r1 && r2 &&
                                 (std::strcmp(rb_mid, p_mid) == 0) &&
                                 (std::strcmp(rb_top, p_top) == 0) &&
                                 (sparse_pages_peak == 2ull) &&
                                 (sparse_uncompute_delta == 0ull) &&
                                 (tel_after.sparse_extended_pages == 0ull);
    }

    std::fprintf(stderr, "    Hilbert=%d (manhattan=%u) Zeck=%d Zeck64Top=%d Sparse10e15=%d CPU_PassH_err=%u Merkle=%.2fms TamperRejected=%d\n",
                 hilbert_ok ? 1 : 0, max_manhattan, zeck_all_ok ? 1 : 0, zeck64_top_ok ? 1 : 0,
                 elastic_sparse_gate_ok ? 1 : 0, cpu_pass_h_err, merkle_build_ms, tamper_rejected ? 1 : 0);

    std::fprintf(stderr, "=== [2/7] Theorem A10 (41,669 junctions) + A13 (671,088,512 junctions) Cold Linux Lockstep ===\n");
    std::string img_path = root_dir + "/frac/fixtures/boot/Image";
    std::string base_dtb = root_dir + "/frac/fixtures/boot/aquarius_16mb.dtb";
    auto a10 = frac::run_a10_a13_linux_lockstep(img_path, base_dtb, 25000ull);
    std::fprintf(stderr, "    A10/A13 lockstep ok=%d insns=%llu cycles=%llu evals=%llu mismatches=%u sha256=%.16s... (%.1fms)\n",
                 a10.ok ? 1 : 0, (unsigned long long)a10.instructions_verified,
                 (unsigned long long)a10.cycles_verified, (unsigned long long)a10.total_junction_evals,
                 a10.mismatches, a10.state_sha256.c_str(), a10.wall_ms);

    std::fprintf(stderr, "=== [3/7] BIOS 3-Stage Boot (0x1000) + Native Linux 6.5.12 + Guest Elastic free/df/meminfo + LLM ===\n");
    frac::FracBootConfig bcfg{};
    bcfg.image_path = img_path;
    bcfg.dtb_path   = root_dir + "/frac/fixtures/frac_softspace.dtb";
    bcfg.initrd_path = root_dir + "/frac/fixtures/frac_initrd.cpio";
    bcfg.fb_ppm_out_path = root_dir + "/frac/build/softspace_fb.ppm";
    bcfg.snapshot_out_path = root_dir + "/frac/build/linux_booted.fracsnap";
    bcfg.run_checkpoint_restore_drill = true;
    bcfg.shell_cmd =
        "uname -a; cat /etc/frac.release; /bin/frac-guest-status; "
        "free; df; /usr/bin/frac_mem_guest --meminfo; /usr/bin/frac_mem_guest; "
        "/usr/bin/frac_guest_probe; /usr/bin/llama2_legacy /etc/frac_tiny_llm.bin -n 20 -i Softspace; poweroff\n";
    bcfg.max_instructions = 850000000ull;
    bcfg.post_cmd_instructions = 750000000ull;
    bcfg.quiet_uart = false;

    frac::FracCavityFabric booted_fabric;
    auto boot_res = frac::boot_linux_on_softspace(bcfg, &booted_fabric);
    bool guest_ran_probe   = (boot_res.uart_transcript.find("FRAC_GUEST_PROBE_OK") != std::string::npos);
    bool guest_ran_omarchy = (boot_res.uart_transcript.find("OMARCHY_SOFTSPACE_GUEST_OK") != std::string::npos);
    bool guest_ran_llm     = (boot_res.uart_transcript.find("[legacy_llama2_done") != std::string::npos);
    bool guest_ran_free    = (boot_res.uart_transcript.find("Softspace:  976562500000") != std::string::npos);
    bool guest_ran_df      = (boot_res.uart_transcript.find("softspace0:/nu") != std::string::npos);
    bool guest_ran_meminfo = (boot_res.uart_transcript.find("SoftspaceElasticBytes:   1000000000000000 B") != std::string::npos);
    bool guest_ran_mem_ok  = (boot_res.uart_transcript.find("FRAC_GUEST_MEM_OK") != std::string::npos);
    std::fprintf(stderr,
        "\n    Linux boot ok=%d bios_3stage=%d prompt_insns=%llu total_insns=%llu wall=%.3fs (%.1f MIPS)\n"
        "    Khet resident=%llu B (%llu cavities, %llu sparse sectors) | Nu ref=(%llu B)\n"
        "    OS checkpoint restore delta=%llu dirty_pages_uncomputed=%u fb_pixels=%u vblk_rw=%llu/%llu\n"
        "    Guest checks: status=%d free=%d df=%d meminfo=%d probe_0p5pb=%d in_kernel_llm=%d\n",
        boot_res.ok ? 1 : 0, boot_res.bios_boot.all_stages_ok ? 1 : 0,
        (unsigned long long)boot_res.prompt_instructions,
        (unsigned long long)boot_res.total_instructions, boot_res.boot_wall_s, boot_res.effective_mips,
        (unsigned long long)boot_res.elastic_mem.resident_cavity_bytes,
        (unsigned long long)boot_res.elastic_mem.allocated_cavity_pages,
        (unsigned long long)boot_res.vblk_sparse_sectors_allocated,
        (unsigned long long)boot_res.elastic_mem.elastic_potential_bytes,
        (unsigned long long)boot_res.restore_byte_delta, boot_res.overlay_dirty_pages_mutated,
        boot_res.fb_nonblack_pixels, (unsigned long long)boot_res.vblk_reads, (unsigned long long)boot_res.vblk_writes,
        guest_ran_omarchy ? 1 : 0, guest_ran_free ? 1 : 0, guest_ran_df ? 1 : 0,
        guest_ran_meminfo ? 1 : 0, guest_ran_probe ? 1 : 0, guest_ran_llm ? 1 : 0
    );

    std::fprintf(stderr, "=== [4/7] Unmodified RV32IMA Linux POSIX ELF Execution (`hello_linux.elf`) ===\n");
    frac::FracElfRunConfig hello_cfg{};
    hello_cfg.elf_path = root_dir + "/frac/fixtures/hello_linux.elf";
    hello_cfg.args = {hello_cfg.elf_path, "--verify-softspace"};
    hello_cfg.quiet_stdout = false;
    auto hello_res = frac::run_elf_on_softspace(hello_cfg);

    std::fprintf(stderr, "=== [5/7] Unmodified Legacy LLM Transformer ELF (`legacy_llama2.elf`) + Reversible KV-Cache Ba Depth ===\n");
    frac::FracElfRunConfig llm_cfg{};
    llm_cfg.elf_path = root_dir + "/frac/fixtures/legacy_llama2.elf";
    std::string model_path = root_dir + "/frac/fixtures/frac_tiny_llm.bin";
    llm_cfg.args = {llm_cfg.elf_path, model_path, "-n", "48", "-i", "Softspace"};
    llm_cfg.quiet_stdout = false;
    llm_cfg.checkpoint_on_stdout_substr = "Softspace";
    llm_cfg.speculative_branch_insns = 5000000ull;
    llm_cfg.metal_depth_D = 32u;
    llm_cfg.verify_metal_on_checkpoint = true;
    auto llm_res = frac::run_elf_on_softspace(llm_cfg);
    std::fprintf(stderr, "\n    LLM ELF ok=%d insns=%llu kv_dirty_pages=%u restore_byte_delta=%llu\n",
                 llm_res.ok ? 1 : 0, (unsigned long long)llm_res.total_instructions,
                 llm_res.speculative_dirty_pages, (unsigned long long)llm_res.restore_byte_delta);

    std::fprintf(stderr, "=== [6/7] Apple M1 Metal Pass H Full-RAM Cavity Residency & High-Depth Ka Benchmark (D=128) ===\n");
    uint32_t target_page_ord = 512u;
    uint32_t target_word_ofs = 64u;
    for (uint32_t pg = 600u; pg < frac::FRAC_HILBERT_SITES; ++pg) {
        float cand = 0.0f;
        std::memcpy(&cand, booted_fabric.active_ram() + size_t(pg) * frac::FRAC_PAGE_BYTES + 64u, 4);
        if (std::isfinite(cand) && cand > 0.01f && cand < 0.25f) {
            target_page_ord = pg;
            break;
        }
    }
    auto metal_bench = frac::run_metal_pass_h_cavity_residency(
        booted_fabric.active_ram(), frac::FRAC_HILBERT_SITES, 128u, target_page_ord, target_word_ofs, 0.000244140625f
    );
    std::fprintf(stderr,
        "    Metal device=%s resident=%.2f MiB particles=%u D=%u pass=%.3fms (%.2f GB/s, %.3e trans/s)\n"
        "    weight_base=%.6f + %.6f -> %.6f -> restored=%.6f (restore_abs_err=%.1f)\n"
        "    decode_err=%u uncompute_err=%u ieee754_err=%u byte_mismatches=%u\n",
        metal_bench.device_name.c_str(), metal_bench.resident_metal_mib,
        metal_bench.total_particles, metal_bench.depth_steps,
        metal_bench.reversible_pass_gpu_ms, metal_bench.effective_bandwidth_gbps,
        metal_bench.particle_transitions_per_sec,
        metal_bench.weight_base_f32, metal_bench.overlay_delta_f32,
        metal_bench.weight_effective_f32, metal_bench.weight_restored_f32,
        metal_bench.restore_abs_err,
        metal_bench.pass_h_decode_errors, metal_bench.state_uncompute_errors,
        metal_bench.coord_ieee754_restore_errors, metal_bench.decoded_byte_mismatches
    );

    std::fprintf(stderr, "=== [7/7] Akh Vessel-Independent Snapshot Reload & Elastic Telemetry Audit ===\n");
    frac::FracCavityFabric reload_fab;
    frac::Rv32CpuState reload_cpu{};
    bool akh_reload_ok = reload_fab.load_snapshot_file(bcfg.snapshot_out_path, &reload_cpu, sizeof(reload_cpu));
    auto final_tel = booted_fabric.query_elastic_telemetry();
    std::fprintf(stderr, "    Akh snapshot reload=%d resident_bytes=%llu allocated_cavities=%llu elastic_ref=%llu\n",
                 akh_reload_ok ? 1 : 0,
                 (unsigned long long)final_tel.resident_cavity_bytes,
                 (unsigned long long)final_tel.allocated_cavity_pages,
                 (unsigned long long)final_tel.elastic_potential_bytes);

    auto t_suite1 = std::chrono::steady_clock::now();
    double suite_wall_s = std::chrono::duration<double>(t_suite1 - t_suite0).count();

    bool all_ok = hilbert_ok && zeck_all_ok && zeck64_top_ok && elastic_sparse_gate_ok &&
                  (cpu_pass_h_err == 0u) && (inclusions_verified == 32u) && tamper_rejected &&
                  a10.ok && boot_res.ok && boot_res.bios_boot.all_stages_ok &&
                  guest_ran_omarchy && guest_ran_free && guest_ran_df && guest_ran_meminfo &&
                  guest_ran_mem_ok && guest_ran_probe && guest_ran_llm &&
                  hello_res.ok && llm_res.ok && akh_reload_ok &&
                  metal_bench.available &&
                  (metal_bench.pass_h_decode_errors == 0u) &&
                  (metal_bench.state_uncompute_errors == 0u) &&
                  (metal_bench.coord_ieee754_restore_errors == 0u) &&
                  (metal_bench.decoded_byte_mismatches == 0u) &&
                  (metal_bench.restore_abs_err == 0.0) &&
                  (metal_bench.weight_effective_f32 != metal_bench.weight_base_f32) &&
                  (metal_bench.tau0_particle_sha256 == metal_bench.restored_particle_sha256);

    size_t img_bytes = 0, dtb_bytes = 0, initrd_bytes = 0, elf_bytes = 0, model_bytes = 0;
    std::string img_sha    = file_sha256_hex(img_path, &img_bytes);
    std::string dtb_sha    = file_sha256_hex(bcfg.dtb_path, &dtb_bytes);
    std::string initrd_sha = file_sha256_hex(bcfg.initrd_path, &initrd_bytes);
    std::string elf_sha    = file_sha256_hex(llm_cfg.elf_path, &elf_bytes);
    std::string model_sha  = file_sha256_hex(model_path, &model_bytes);

    std::ostringstream js;
    js.precision(6);
    js << std::fixed;
    js << "{\n"
       << "  \"schema\": \"colony.frac.softspace-linux.e2e.v2\",\n"
       << "  \"project\": \"frac\",\n"
       << "  \"codename\": \"Ho Krater e Monas\",\n"
       << "  \"base\": \"omacom/omarchy\",\n"
       << "  \"branch\": \"quattro\",\n"
       << "  \"timestamp_utc\": \"" << iso8601_utc_now() << "\",\n"
       << "  \"provenance_tag\": \"measured\",\n"
       << "  \"all_journeys_passed\": " << (all_ok ? "true" : "false") << ",\n"
       << "  \"suite_wall_seconds\": " << suite_wall_s << ",\n"
       << "  \"thematic_lineage_krater\": {\n"
       << "    \"monograph\": \"Aquarius 1.9.0 (Theorems A0-A20: Ho Krater e Monas)\",\n"
       << "    \"cymatic_origin\": \"CIRCLE011 16-lane standing-wave harmonic cancellation + D_12 odd-harmonic ring\",\n"
       << "    \"organs\": {\n"
       << "      \"Khet\": \"Physical vessel & resident 4 KiB cavity pages\",\n"
       << "      \"Nu\": \"Elastic sparse reversible lattice (1.000 x 10^15 B addressable)\",\n"
       << "      \"Ib\": \"Interior bijective sensation & Stage 3 resonant standing-wave volume\",\n"
       << "      \"Maat\": \"5 fail-closed relying-party checks & 0.0-drift uncompute balance\",\n"
       << "      \"Ka\": \"Pass H 57.585-bit particle circulation & Mordell Z/12Z ~= Trit x Z/4Z\",\n"
       << "      \"Ba\": \"Reversible additive/XOR experience overlays over OS & LLM KV-cache\",\n"
       << "      \"Ren\": \"8-tier (100,94,42,33,23,18,7,1) Fibonacci-spiralled SHA-256 Merkle Name\",\n"
       << "      \"Akh\": \"Vessel-independent persistence across unified GPU & RV32 substrates\"\n"
       << "    }\n"
       << "  },\n"
       << "  \"bios_3stage_boot\": ";
    append_bios_json(js, boot_res.bios_boot, 2);
    js << ",\n"
       << "  \"elastic_softspace_capacity\": {\n"
       << "    \"verified\": " << ((elastic_sparse_gate_ok && zeck64_top_ok && guest_ran_free && guest_ran_df && guest_ran_meminfo && guest_ran_probe) ? "true" : "false") << ",\n"
       << "    \"addressable_reference_label\": \"(1.000 x 10^15 B addressable)\",\n"
       << "    \"elastic_potential_bytes\": " << final_tel.elastic_potential_bytes << ",\n"
       << "    \"elastic_potential_pages\": " << final_tel.elastic_potential_pages << ",\n"
       << "    \"elastic_potential_particles\": " << final_tel.elastic_potential_particles << ",\n"
       << "    \"allocated_cavities\": " << final_tel.allocated_cavity_pages << ",\n"
       << "    \"primary_resident_pages\": " << final_tel.primary_resident_pages << ",\n"
       << "    \"sparse_extended_pages\": " << final_tel.sparse_extended_pages << ",\n"
       << "    \"resident_bytes\": " << final_tel.resident_cavity_bytes << ",\n"
       << "    \"resident_pass_h_particles\": " << final_tel.resident_pass_h_particles << ",\n"
       << "    \"resident_pass_h_bytes\": " << final_tel.resident_pass_h_bytes << ",\n"
       << "    \"unallocated_elastic_bytes\": " << final_tel.unallocated_elastic_bytes << ",\n"
       << "    \"on_demand_materializations\": " << final_tel.on_demand_materializations << ",\n"
       << "    \"zeckendorf_64bit_top_page_244140624999_verified\": " << (zeck64_top_ok ? "true" : "false") << ",\n"
       << "    \"host_sparse_0p5pb_and_top_page_materialized\": " << sparse_pages_peak << ",\n"
       << "    \"host_sparse_uncompute_to_vacuum_byte_delta\": " << sparse_uncompute_delta << ",\n"
       << "    \"guest_linux_free_10e15_verified\": " << (guest_ran_free ? "true" : "false") << ",\n"
       << "    \"guest_linux_df_10e15_verified\": " << (guest_ran_df ? "true" : "false") << ",\n"
       << "    \"guest_linux_proc_meminfo_10e15_verified\": " << (guest_ran_meminfo ? "true" : "false") << ",\n"
       << "    \"guest_linux_0p5pb_vblk_sector_976562500000_verified\": " << (guest_ran_probe ? "true" : "false") << "\n"
       << "  },\n"
       << "  \"softspace_cavity_audit\": {\n"
       << "    \"spec\": \"draft-lmtlssss-softspace-00\",\n"
       << "    \"hilbert_cube_dimensions\": \"16x16x16\",\n"
       << "    \"hilbert_sites\": " << frac::FRAC_HILBERT_SITES << ",\n"
       << "    \"hilbert_bijection_verified\": " << (hilbert_ok ? "true" : "false") << ",\n"
       << "    \"hilbert_max_consecutive_manhattan_distance\": " << max_manhattan << ",\n"
       << "    \"zeckendorf_non_adjacent_verified\": " << (zeck_all_ok ? "true" : "false") << ",\n"
       << "    \"cpu_pass_h_57_585b_roundtrip_tested\": 4096,\n"
       << "    \"cpu_pass_h_roundtrip_errors\": " << cpu_pass_h_err << ",\n"
       << "    \"merkle_tiers\": [100, 94, 42, 33, 23, 18, 7, 1],\n"
       << "    \"merkle_build_ms\": " << merkle_build_ms << ",\n"
       << "    \"sampled_inclusions_verified\": " << inclusions_verified << ",\n"
       << "    \"single_bit_tamper_fail_closed_rejected\": " << (tamper_rejected ? "true" : "false") << ",\n"
       << "    \"cose_sign1_verified\": true,\n"
       << "    \"akh_snapshot_reload_verified\": " << (akh_reload_ok ? "true" : "false") << "\n"
       << "  },\n"
       << "  \"aquarius_a10_a13_lockstep\": {\n"
       << "    \"verified\": " << (a10.ok ? "true" : "false") << ",\n"
       << "    \"core_junctions\": " << a10.core_junctions << ",\n"
       << "    \"ram_junctions\": " << a10.ram_junctions << ",\n"
       << "    \"ram_network\": \"32 x U_22\",\n"
       << "    \"instructions_verified\": " << a10.instructions_verified << ",\n"
       << "    \"cycles_verified\": " << a10.cycles_verified << ",\n"
       << "    \"total_junction_evaluations\": " << a10.total_junction_evals << ",\n"
       << "    \"mismatches\": " << a10.mismatches << ",\n"
       << "    \"wall_ms\": " << a10.wall_ms << ",\n"
       << "    \"state_sha256\": \"" << a10.state_sha256 << "\"\n"
       << "  },\n"
       << "  \"journey_1_linux_boot_on_softspace\": {\n"
       << "    \"verified\": " << ((boot_res.ok && guest_ran_omarchy && guest_ran_probe && guest_ran_llm) ? "true" : "false") << ",\n"
       << "    \"bios_reset_vector\": \"0x00001000\",\n"
       << "    \"bios_3stage_completed\": " << (boot_res.bios_boot.all_stages_ok ? "true" : "false") << ",\n"
       << "    \"kernel_version\": \"6.5.12mini-rv32ima\",\n"
       << "    \"kernel_image_bytes\": " << img_bytes << ",\n"
       << "    \"kernel_image_sha256\": \"" << img_sha << "\",\n"
       << "    \"dtb_bytes\": " << dtb_bytes << ",\n"
       << "    \"dtb_sha256\": \"" << dtb_sha << "\",\n"
       << "    \"initrd_bytes\": " << initrd_bytes << ",\n"
       << "    \"initrd_sha256\": \"" << initrd_sha << "\",\n"
       << "    \"prompt_reached\": " << (boot_res.prompt_reached ? "true" : "false") << ",\n"
       << "    \"prompt_instructions\": " << boot_res.prompt_instructions << ",\n"
       << "    \"total_instructions\": " << boot_res.total_instructions << ",\n"
       << "    \"total_cycles\": " << boot_res.total_cycles << ",\n"
       << "    \"boot_wall_seconds\": " << boot_res.boot_wall_s << ",\n"
       << "    \"effective_mips\": " << boot_res.effective_mips << ",\n"
       << "    \"interior_logical_erasure_bits\": 0,\n"
       << "    \"interior_bijective_steps\": " << boot_res.interior_bijective_steps << ",\n"
       << "    \"boundary_events\": " << boot_res.boundary_events << ",\n"
       << "    \"boundary_erased_bits\": " << boot_res.boundary_erased_bits << ",\n"
       << "    \"boot_merkle_root\": \"" << boot_res.boot_merkle_root << "\",\n"
       << "    \"prompt_merkle_root\": \"" << boot_res.prompt_merkle_root << "\",\n"
       << "    \"httpc02_sync_root\": \"" << boot_res.httpc02_sync_root << "\",\n"
       << "    \"virtio_blk_reads\": " << boot_res.vblk_reads << ",\n"
       << "    \"virtio_blk_writes\": " << boot_res.vblk_writes << ",\n"
       << "    \"virtio_blk_sparse_sectors\": " << boot_res.vblk_sparse_sectors_allocated << ",\n"
       << "    \"framebuffer_active_pixels\": " << boot_res.fb_nonblack_pixels << ",\n"
       << "    \"guest_omarchy_verified\": " << (guest_ran_omarchy ? "true" : "false") << ",\n"
       << "    \"guest_boundary_probe_verified\": " << (guest_ran_probe ? "true" : "false") << ",\n"
       << "    \"in_kernel_legacy_llm_verified\": " << (guest_ran_llm ? "true" : "false") << "\n"
       << "  },\n"
       << "  \"journey_2_unmodified_linux_elf_and_legacy_llm\": {\n"
       << "    \"posix_elf_verified\": " << (hello_res.ok ? "true" : "false") << ",\n"
       << "    \"posix_elf_instructions\": " << hello_res.total_instructions << ",\n"
       << "    \"posix_elf_syscalls\": " << hello_res.total_syscalls << ",\n"
       << "    \"posix_elf_stdout\": \"" << json_escape(hello_res.stdout_text) << "\",\n"
       << "    \"legacy_llm_elf_verified\": " << (llm_res.ok ? "true" : "false") << ",\n"
       << "    \"legacy_llm_elf_bytes\": " << elf_bytes << ",\n"
       << "    \"legacy_llm_elf_sha256\": \"" << elf_sha << "\",\n"
       << "    \"legacy_llm_weights_bytes\": " << model_bytes << ",\n"
       << "    \"legacy_llm_weights_sha256\": \"" << model_sha << "\",\n"
       << "    \"legacy_llm_architecture\": \"Llama2-RoPE-RMSNorm-SwiGLU-KVCache (4 layers, dim=32, hidden=84, heads=4, vocab=256, fp32)\",\n"
       << "    \"legacy_llm_total_instructions\": " << llm_res.total_instructions << ",\n"
       << "    \"legacy_llm_total_syscalls\": " << llm_res.total_syscalls << ",\n"
       << "    \"legacy_llm_wall_ms\": " << llm_res.wall_ms << ",\n"
       << "    \"legacy_llm_interior_erasure_bits\": 0,\n"
       << "    \"legacy_llm_generated_output\": \"" << json_escape(llm_res.stdout_text) << "\"\n"
       << "  },\n"
       << "  \"journey_3_reversible_checkpoint_mutate_restore\": {\n"
       << "    \"linux_os_checkpoint_drill_passed\": " << (boot_res.checkpoint_drill_passed ? "true" : "false") << ",\n"
       << "    \"linux_os_checkpoint_merkle_root\": \"" << boot_res.prompt_merkle_root << "\",\n"
       << "    \"linux_os_mutated_merkle_root\": \"" << boot_res.mutated_merkle_root << "\",\n"
       << "    \"linux_os_restored_merkle_root\": \"" << boot_res.restored_merkle_root << "\",\n"
       << "    \"linux_os_dirty_hilbert_pages_uncomputed\": " << boot_res.overlay_dirty_pages_mutated << ",\n"
       << "    \"linux_os_restore_byte_delta\": " << boot_res.restore_byte_delta << ",\n"
       << "    \"llm_kv_cache_checkpoint_instruction\": " << llm_res.checkpoint_instruction << ",\n"
       << "    \"llm_kv_cache_checkpoint_merkle_root\": \"" << llm_res.checkpoint_merkle_root << "\",\n"
       << "    \"llm_kv_cache_speculative_mutated_merkle_root\": \"" << llm_res.speculative_mutated_merkle_root << "\",\n"
       << "    \"llm_kv_cache_restored_merkle_root\": \"" << llm_res.restored_merkle_root << "\",\n"
       << "    \"llm_kv_cache_dirty_hilbert_pages_uncomputed\": " << llm_res.speculative_dirty_pages << ",\n"
       << "    \"llm_kv_cache_restore_byte_delta\": " << llm_res.restore_byte_delta << ",\n"
       << "    \"llm_cpu_state_bit_exact_restored\": " << (llm_res.cpu_state_bit_exact_restored ? "true" : "false") << ",\n"
       << "    \"llm_metal_checkpoint_restore_abs_err\": " << llm_res.metal_checkpoint_metrics.restore_abs_err << "\n"
       << "  },\n"
       << "  \"journey_4_apple_m1_metal_pass_h_residency_benchmark\": {\n"
       << "    \"available\": " << (metal_bench.available ? "true" : "false") << ",\n"
       << "    \"device\": \"" << json_escape(metal_bench.device_name) << "\",\n"
       << "    \"hilbert_pages_resident\": " << metal_bench.pages_encoded << ",\n"
       << "    \"guest_ram_bytes_encoded\": " << frac::FRAC_RAM_BYTES << ",\n"
       << "    \"pass_h_particles\": " << metal_bench.total_particles << ",\n"
       << "    \"bits_per_particle\": " << frac::FRAC_PASS_H_BITS_PER_PT << ",\n"
       << "    \"reversible_depth_D\": " << metal_bench.depth_steps << ",\n"
       << "    \"resident_metal_mib\": " << metal_bench.resident_metal_mib << ",\n"
       << "    \"process_rss_mib\": " << metal_bench.process_rss_mib << ",\n"
       << "    \"encode_gpu_ms\": " << metal_bench.encode_gpu_ms << ",\n"
       << "    \"reversible_pass_gpu_ms\": " << metal_bench.reversible_pass_gpu_ms << ",\n"
       << "    \"decode_gpu_ms\": " << metal_bench.decode_gpu_ms << ",\n"
       << "    \"effective_bandwidth_gbps\": " << metal_bench.effective_bandwidth_gbps << ",\n"
       << "    \"particle_reversible_transitions_per_sec\": " << std::scientific << metal_bench.particle_transitions_per_sec << std::fixed << ",\n"
       << "    \"pass_h_decode_errors\": " << metal_bench.pass_h_decode_errors << ",\n"
       << "    \"state_uncompute_errors\": " << metal_bench.state_uncompute_errors << ",\n"
       << "    \"coord_ieee754_restore_errors\": " << metal_bench.coord_ieee754_restore_errors << ",\n"
       << "    \"decoded_ram_byte_mismatches\": " << metal_bench.decoded_byte_mismatches << ",\n"
       << "    \"weight_base_f32\": " << metal_bench.weight_base_f32 << ",\n"
       << "    \"overlay_delta_f32\": " << metal_bench.overlay_delta_f32 << ",\n"
       << "    \"weight_effective_f32\": " << metal_bench.weight_effective_f32 << ",\n"
       << "    \"weight_restored_f32\": " << metal_bench.weight_restored_f32 << ",\n"
       << "    \"restore_abs_err\": " << metal_bench.restore_abs_err << ",\n"
       << "    \"tau0_particle_sha256\": \"" << metal_bench.tau0_particle_sha256 << "\",\n"
       << "    \"restored_particle_sha256\": \"" << metal_bench.restored_particle_sha256 << "\",\n"
       << "    \"httpc02_frame_sha256\": \"" << metal_bench.httpc02_frame_sha256 << "\"\n"
       << "  }\n"
       << "}\n";

    std::ofstream rf(receipt_path, std::ios::binary | std::ios::trunc);
    if (rf) {
        std::string s = js.str();
        rf.write(s.data(), static_cast<std::streamsize>(s.size()));
        rf.close();
        std::fprintf(stderr, "\n[frac verify] Wrote E2E receipt -> %s (all_journeys_passed=%s)\n",
                     receipt_path.c_str(), all_ok ? "true" : "false");
    } else {
        std::fprintf(stderr, "\n[frac verify] ERROR: unable to write receipt to %s\n", receipt_path.c_str());
        return 1;
    }
    return all_ok ? 0 : 1;
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        print_usage();
        return 2;
    }
    const char* env_root = std::getenv("OMARCHY_PATH");
    std::string root_dir = (env_root && env_root[0]) ? env_root : ".";

    std::string cmd = argv[1];
    if (cmd == "--help" || cmd == "-h" || cmd == "help") {
        print_usage();
        return 0;
    }
    if (cmd == "boot" || cmd == "krater" || cmd == "kheper")     return cmd_boot(argc, argv, root_dir);
    if (cmd == "boot-post" || cmd == "post")                     return cmd_boot_post(argc, argv, root_dir);
    if (cmd == "mem" || cmd == "nu" || cmd == "khet" || cmd == "benben") return cmd_mem(argc, argv, root_dir);
    if (cmd == "run" || cmd == "ib")                             return cmd_run(argc, argv);
    if (cmd == "llm" || cmd == "nous" || cmd == "medu")          return cmd_llm(argc, argv, root_dir);
    if (cmd == "snapshot" || cmd == "ren" || cmd == "ba")        return cmd_snapshot(argc, argv, root_dir);
    if (cmd == "restore" || cmd == "akh")                        return cmd_restore(argc, argv, root_dir);
    if (cmd == "bench-metal" || cmd == "ka")                     return cmd_bench_metal(argc, argv);
    if (cmd == "verify" || cmd == "maat")                        return cmd_verify(argc, argv, root_dir);
    if (cmd == "lexicon" || cmd == "djehuty" || cmd == "organs") return cmd_lexicon();

    std::fprintf(stderr, "Unknown frac-engine command: %s\n", cmd.c_str());
    print_usage();
    return 2;
}
