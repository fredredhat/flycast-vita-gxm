#pragma once
// GXM24: LIVE Dreamcast PowerVR2 -> CPU-prepared triangles; memory-safe GXM23 successor.
// NO additional sceGxm context is created. vitaGL still displays the game.
// Hooks immediately after ta_parse, same point as GXM19.
#ifdef __vita__
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <cstdlib>
#include <psp2/kernel/processmgr.h>

struct Gxm23Vertex {
    float x, y, z;      // projected to Vita-friendly NDC (X/Y) + test depth
    float u, v;         // original PowerVR UV
    float rawZ;         // original decoded PVR reciprocal depth
    u32 color;          // original vertex color, packed RGBA bytes
};
struct Gxm23Triangle {
    Gxm23Vertex v[3];
    u32 tcw;            // key of the decoded texture state
    u32 tsp;            // texture/polygon state (sampler settings)
};
struct Gxm23DiskHeader {
    char magic[8];       // "GXM23V1" plus zero byte
    u32 version;
    u32 count;
    u32 sourceVertices;
    u32 sourceIndices;
    u32 sourceOpaque;
    u32 stride;
};
static_assert(sizeof(Gxm23Vertex) == 28, "GXM23 vertex ABI changed");
static_assert(sizeof(Gxm23Triangle) == 92, "GXM23 triangle ABI changed");

static const int GXM23_MAX_TRIANGLES = 8192;
struct Gxm23Packet {
    Gxm23Triangle triangles[GXM23_MAX_TRIANGLES];
    int count;
    int acceptedPolys;
    int degenerate;
    int rejected;
    int offscreen;
    int capacityReached;
};

#include "gxm25_gpu_bridge.h"

static inline bool gxm23FiniteVertex(const Vertex& v) {
    return std::isfinite(v.x) && std::isfinite(v.y) &&
           std::isfinite(v.z) && std::isfinite(v.u) && std::isfinite(v.v);
}
static inline u32 gxm23PackColor(const Vertex& v) {
    return (u32)v.col[0] | ((u32)v.col[1] << 8) |
           ((u32)v.col[2] << 16) | ((u32)v.col[3] << 24);
}
static inline Gxm23Vertex gxm23Convert(const Vertex& src) {
    Gxm23Vertex dst = {};
    dst.x = src.x / 320.f - 1.f;
    dst.y = 1.f - src.y / 240.f;
    dst.z = 1.f - src.z;
    if (dst.z < 0.f) dst.z = 0.f;
    if (dst.z > 1.f) dst.z = 1.f;
    dst.u = src.u;
    dst.v = src.v;
    dst.rawZ = src.z;
    dst.color = gxm23PackColor(src);
    return dst;
}
static inline bool gxm23OutsideView(const Vertex& a, const Vertex& b, const Vertex& c) {
    return (a.x < 0.f && b.x < 0.f && c.x < 0.f) ||
           (a.x > 640.f && b.x > 640.f && c.x > 640.f) ||
           (a.y < 0.f && b.y < 0.f && c.y < 0.f) ||
           (a.y > 480.f && b.y > 480.f && c.y > 480.f);
}

// Called synchronously while 'r' is valid. No Flycast pointers are retained.
static inline void gxm23Prepare(const rend_context& r, Gxm23Packet& packet) {
    packet.count = packet.acceptedPolys = packet.degenerate = 0;
    packet.rejected = packet.offscreen = packet.capacityReached = 0;
    const int nv = r.verts.used();
    const int ni = r.idx.used();
    if (nv < 1 || ni < 3 || !r.verts.head() || !r.idx.head()) return;
    const Vertex* vs = r.verts.head();
    const u32* ix = r.idx.head();
    const PolyParam* poly = r.global_param_op.head();
    const int polys = r.global_param_op.used();

    // Exclude OP[0]: reserved background polygon in Flycast's rend_context::Clear.
    for (int p = 1; p < polys; ++p) {
        const PolyParam& q = poly[p];
        if (q.count < 3) continue;
        if (q.first > (u32)ni || q.count > (u32)ni - q.first) {
            ++packet.rejected;
            continue;
        }
        ++packet.acceptedPolys;
        for (u32 j = 2; j < q.count; ++j) {
            // Triangle strip parity alternates the first two vertices.
            const u32 a = ix[q.first + ((j & 1u) ? j - 1 : j - 2)];
            const u32 b = ix[q.first + ((j & 1u) ? j - 2 : j - 1)];
            const u32 c = ix[q.first + j];
            if (a >= (u32)nv || b >= (u32)nv || c >= (u32)nv) {
                ++packet.rejected; continue;
            }
            if (a == b || a == c || b == c ||
                !gxm23FiniteVertex(vs[a]) ||
                !gxm23FiniteVertex(vs[b]) ||
                !gxm23FiniteVertex(vs[c])) {
                ++packet.degenerate; continue;
            }
            const double area = (double)(vs[b].x-vs[a].x)*(vs[c].y-vs[a].y)
                              - (double)(vs[b].y-vs[a].y)*(vs[c].x-vs[a].x);
            if (!std::isfinite(area) || std::fabs(area) < 1e-5) {
                ++packet.degenerate; continue;
            }
            if (gxm23OutsideView(vs[a],vs[b],vs[c])) {
                ++packet.offscreen; continue;
            }
            if (packet.count >= GXM23_MAX_TRIANGLES) {
                packet.capacityReached = 1;
                return;
            }
            Gxm23Triangle& dst = packet.triangles[packet.count++];
            dst.v[0] = gxm23Convert(vs[a]);
            dst.v[1] = gxm23Convert(vs[b]);
            dst.v[2] = gxm23Convert(vs[c]);
            dst.tcw = q.tcw.full;
            dst.tsp = q.tsp.full;
        }
    }
}


// Deliberately all on the render thread: no unsafe sharing with a second GPU context.
// Single CPU packet; no hardware consumer yet. Allocated lazily after Flycast VM init.
static inline uint32_t gxm23Hash(const Gxm23Packet& packet) {
    uint32_t h = 2166136261u;
    const int n = packet.count < 16 ? packet.count : 16;
    for (int i = 0; i < n; ++i) {
        const unsigned char* bytes = reinterpret_cast<const unsigned char*>(&packet.triangles[i]);
        for (unsigned int j = 0; j < sizeof(Gxm23Triangle); ++j) {
            h = (h ^ bytes[j]) * 16777619u;
        }
    }
    h = (h ^ (uint32_t)packet.count) * 16777619u;
    return h;
}

static inline void gxm23LivePipeline(TA_context* ctx, bool parsed) {
    if (!parsed || !ctx || ctx->rend.isRTT || ctx->rend.isRenderFramebuffer)
        return;
    // Do not reserve 1.44 MiB of .bss during Flycast VM initialization.
    // One packet is sufficient until a separate sceGxm consumer actually exists.
    static Gxm23Packet* packetPtr = nullptr;
    static bool allocationAttempted = false;
    static unsigned long long frame = 0;
    static int reports = 0;
    static bool headerWritten = false;
    static unsigned int lastHash = 0;
    static unsigned int changes = 0;
    static unsigned long long totalUs = 0;
    static unsigned long long maxUs = 0;
    // Initialize on the first render frame, after vmem_platform_init returned.
    // malloc is checked: the pipeline is optional and must never crash Flycast.
    if (!allocationAttempted) {
        allocationAttempted = true;
        packetPtr = static_cast<Gxm23Packet*>(std::malloc(sizeof(Gxm23Packet)));
        std::FILE* status = std::fopen("ux0:/data/gxm24_memfix.txt", "w");
        if (status) {
            std::fprintf(status, "GXM24 lazy packet: %u bytes, status=%s\n",
                         (unsigned int)sizeof(Gxm23Packet),
                         packetPtr ? "OK" : "ALLOC_FAILED");
            std::fclose(status);
        }
    }
    if (!packetPtr) return;
    Gxm23Packet& packet = *packetPtr;
    ++frame;
    // Every decoded non-RTT frame, not sampled once every 8 frames.
    const unsigned long long beginUs = sceKernelGetProcessTimeWide();
    gxm23Prepare(ctx->rend, packet);

    // GXM40_CAPTURE_V1 : photographie des triangles PowerVR décodés.
    // Capture CPU uniquement : aucun nouveau contexte sceGxm.
    {
        static bool captured = false;
        static unsigned int calls = 0;
        ++calls;

        if (!captured && calls > 1200 && packet.count > 0) {
            static const u32 wanted[] = {
                0x4804B600u, 0x480CC400u, 0x48048800u,
                0x480D0900u, 0x080BE180u, 0x080D4200u,
                0x48056100u, 0x48057300u, 0x48055680u,
                0x080D3200u, 0x08054C00u
            };

            unsigned int matched = 0;
            for (int i = 0; i < packet.count; ++i) {
                for (unsigned int k = 0;
                     k < sizeof(wanted) / sizeof(wanted[0]); ++k) {
                    if (packet.triangles[i].tcw == wanted[k]) {
                        ++matched;
                        break;
                    }
                }
            }

            if (matched > 0) {
                std::FILE* f = std::fopen(
                    "ux0:/data/gxm40_frame.bin", "wb");

                if (f) {
                    Gxm23DiskHeader h = {};
                    std::memcpy(h.magic, "GXM40V1", 8);
                    h.version = 1;
                    h.count = (u32)packet.count;
                    h.sourceVertices = (u32)ctx->rend.verts.used();
                    h.sourceIndices = (u32)ctx->rend.idx.used();
                    h.sourceOpaque =
                        (u32)ctx->rend.global_param_op.used();
                    h.stride = sizeof(Gxm23Triangle);

                    const bool ok =
                        std::fwrite(&h, sizeof(h), 1, f) == 1 &&
                        std::fwrite(packet.triangles,
                                    sizeof(Gxm23Triangle),
                                    packet.count, f) ==
                                    (size_t)packet.count;

                    const int closed = std::fclose(f);
                    captured = ok && closed == 0;

                    if (captured) {
                        std::FILE* log = std::fopen(
                            "ux0:/data/gxm40_capture.txt", "w");
                        if (log) {
                            std::fprintf(log,
                                "GXM40V1 triangles=%d matched=%u\n",
                                packet.count, matched);
                            std::fclose(log);
                        }
                    }
                }
            }
        }
    }

    const unsigned long long elapsedUs = sceKernelGetProcessTimeWide() - beginUs;
    gxm25StageFrame(packet, frame);
    totalUs += elapsedUs;
    if (elapsedUs > maxUs) maxUs = elapsedUs;
    unsigned int hash = gxm23Hash(packet);
    if (frame > 1 && hash != lastHash) ++changes;
    lastHash = hash;

    // Sparse IO outside the timed conversion; avoids per-frame flash writes.
    if ((frame % 120ull) != 0ull || reports >= 100)
        return;
    std::FILE* f = std::fopen("ux0:/data/gxm24_live.txt", headerWritten ? "a" : "w");
    if (!f) return;
    if (!headerWritten) {
        std::fprintf(f, "GXM24_LIVE_MEMFIX_V1 (CPU producer, vitaGL renderer)\n");
        std::fprintf(f, "FRAME VERT IND OP PT TR READY_TRIS ACCEPTED DEGEN BAD OUTSIDE FULL HASH CHANGES LAST_US AVG_US MAX_US\n");
    }
    const rend_context& r = ctx->rend;
    const int n = std::fprintf(f,
        "FRAME %llu %d %d %d %d %d %d %d %d %d %d %d %08X %u %llu %llu %llu\n",
        frame, r.verts.used(), r.idx.used(), r.global_param_op.used(),
        r.global_param_pt.used(), r.global_param_tr.used(),
        packet.count, packet.acceptedPolys, packet.degenerate,
        packet.rejected, packet.offscreen, packet.capacityReached,
        hash, changes, elapsedUs, totalUs/frame, maxUs);
    const int closeOk = std::fclose(f);
    if (n > 0 && closeOk == 0) { headerWritten = true; ++reports; }
}
#endif // __vita__
