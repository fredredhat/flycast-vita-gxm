#pragma once
// GXM25H: CPU writes prepared Flycast triangles into a GPU-mapped 256-KiB memblock.
// Independent diagnosis: NO sceGxmDraw, NO additional GXM context, vitaGL still renders.
// Included only after Gxm23Packet has been declared in gxm23_live_pipeline.h.

#include <cstdint>
#include <cstdio>

#ifdef GXM25H_HOST_TEST
using SceUID = int;
static const int SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE = 1;
static const int SCE_GXM_MEMORY_ATTRIB_READ = 1;
extern "C" {
int sceKernelAllocMemBlock(const char*, int, unsigned int, void*);
int sceKernelGetMemBlockBase(SceUID, void**);
int sceGxmMapMemory(void*, unsigned int, int);
int sceKernelFreeMemBlock(SceUID);
unsigned long long sceKernelGetProcessTimeWide();
}
#else
#include <psp2/gxm.h>
#include <psp2/kernel/sysmem.h>
#include <psp2/kernel/processmgr.h>
#endif

extern "C" void vglGxm26BQueueTriangle(const void* vertices);

struct Gxm25HVertex {
    float x, y, rawZ, u, v;
    uint32_t color;
};
struct Gxm25HTriangle {
    Gxm25HVertex v[3];
    uint32_t tcw;
    uint32_t tsp;
};
static_assert(sizeof(Gxm25HVertex) == 24, "GXM25H vertex size changed");
static_assert(sizeof(Gxm25HTriangle) == 80, "GXM25H triangle size changed");

static inline bool gxm25StageFrame(const Gxm23Packet& packet, unsigned long long frame) {
    constexpr unsigned int kMapBytes = 256u * 1024u;
    constexpr unsigned int kTriangleCap = 2048u; // 160 KiB written max, 96 KiB headroom
    static_assert(kTriangleCap * sizeof(Gxm25HTriangle) <= kMapBytes, "GPU buffer overflow");

    static bool attempted = false;
    static SceUID memUid = -1;
    static void* gpuBase = nullptr;
    static bool mapped = false;
    static int allocRc = 0;
    static int baseRc = 0;
    static int mapRc = 0;
    static bool headerWritten = false;
    static uint32_t previousHash = 0;
    static unsigned int changes = 0;
    static unsigned long long totalWriteUs = 0;
    static unsigned int measuredFrames = 0;
    static unsigned long long maxWriteUs = 0;

    if (!attempted) {
        attempted = true;
        memUid = sceKernelAllocMemBlock("gxm25h_write256",
                  SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE, kMapBytes, nullptr);
        if (memUid < 0) {
            allocRc = memUid;
        } else {
            baseRc = sceKernelGetMemBlockBase(memUid, &gpuBase);
            if (baseRc == 0 && gpuBase != nullptr) {
                mapRc = sceGxmMapMemory(gpuBase, kMapBytes, SCE_GXM_MEMORY_ATTRIB_READ);
                mapped = (mapRc == 0);
            } else if (baseRc == 0) {
                baseRc = -1;
            }
            if (!mapped) {
                sceKernelFreeMemBlock(memUid);
                memUid = -1;
                gpuBase = nullptr;
            }
        }
    }

    const unsigned int available = packet.count > 0 ? static_cast<unsigned int>(packet.count) : 0u;
    const unsigned int written = mapped ? (available < kTriangleCap ? available : kTriangleCap) : 0u;
    const unsigned int remaining = available - written;
    const unsigned long long startUs = sceKernelGetProcessTimeWide();
    // This is a CPU-only staging diagnostic. The GPU does NOT consume the memory yet.
    auto* dst = static_cast<Gxm25HTriangle*>(gpuBase);
    for (unsigned int i = 0; i < written; ++i) {
        const Gxm23Triangle& src = packet.triangles[i];
        for (unsigned int j = 0; j < 3; ++j) {
            dst[i].v[j].x = src.v[j].x;
            dst[i].v[j].y = src.v[j].y;
            dst[i].v[j].rawZ = src.v[j].rawZ;
            dst[i].v[j].u = src.v[j].u;
            dst[i].v[j].v = src.v[j].v;
            dst[i].v[j].color = src.v[j].color;
        }
        dst[i].tcw = src.tcw;
        dst[i].tsp = src.tsp;
    }
    // GXM30: 512 immutable snapshots of three real Dreamcast triangles.
    // Each GPU slot is written only once.
    struct NativeVertex {
        float x, y, z;
        uint32_t color;
    };
    static_assert(sizeof(NativeVertex) == 16,
                  "Native vertex must be 16 bytes");

    constexpr unsigned int kDynamicSlots = 1u;
    constexpr unsigned int kVerticesPerSlot = 300u;

    static_assert(
        kTriangleCap * sizeof(Gxm25HTriangle) +
        kDynamicSlots * kVerticesPerSlot * sizeof(NativeVertex)
        <= kMapBytes,
        "GXM30 vertex slots exceed mapped memory"
    );

    // GXM33: one reusable producer staging region.

    if (mapped && frame > 1200ull &&
        written >= 128u) {

        // GXM32: select 30 valid PVR triangles by projected area.
        constexpr unsigned int kSelected = 100u;

        unsigned int bestIndex[kSelected] = {};
        double bestArea[kSelected] = {};

        for (unsigned int i = 0; i < written; ++i) {
            const auto& t = dst[i];
            bool valid = true;

            for (unsigned int j = 0; j < 3; ++j) {
                if (!(t.v[j].x > -1.2f && t.v[j].x < 1.2f &&
                      t.v[j].y > -1.2f && t.v[j].y < 1.2f)) {
                    valid = false;
                    break;
                }
            }

            if (!valid)
                continue;

            const double area =
                double(t.v[1].x - t.v[0].x) *
                double(t.v[2].y - t.v[0].y) -
                double(t.v[1].y - t.v[0].y) *
                double(t.v[2].x - t.v[0].x);

            const double absArea = area < 0.0 ? -area : area;

            if (!(absArea > 0.002 && absArea < 2.0))
                continue;

            for (unsigned int slot = 0; slot < kSelected; ++slot) {
                if (absArea > bestArea[slot]) {
                    for (unsigned int k = kSelected - 1u;
                         k > slot; --k) {
                        bestArea[k] = bestArea[k - 1u];
                        bestIndex[k] = bestIndex[k - 1u];
                    }
                    bestArea[slot] = absArea;
                    bestIndex[slot] = i;
                    break;
                }
            }
        }

        if (bestArea[kSelected - 1u] > 0.0) {
            auto* tri = reinterpret_cast<NativeVertex*>(
                static_cast<unsigned char*>(gpuBase) +
                kTriangleCap * sizeof(Gxm25HTriangle) +
                0u * kVerticesPerSlot * sizeof(NativeVertex));

            for (unsigned int i = 0; i < kSelected; ++i) {
                const auto& src = dst[bestIndex[i]];

                for (unsigned int j = 0; j < 3; ++j) {
                    NativeVertex& v = tri[i * 3u + j];
                    v.x = src.v[j].x;
                    v.y = src.v[j].y;
                    float z = 1.0f - src.v[j].rawZ;
                    if (z < 0.0f) z = 0.0f;
                    if (z > 1.0f) z = 1.0f;
                    v.z = z;
                    v.color = src.v[j].color;
                }
            }

            // GXM33: no snapshot counter.
            vglGxm26BQueueTriangle(tri);
        }
    }
    const unsigned long long writeUs = sceKernelGetProcessTimeWide() - startUs;
    if (mapped) {
        totalWriteUs += writeUs;
        ++measuredFrames;
        if (writeUs > maxWriteUs) maxWriteUs = writeUs;
    }
    // Lightweight fingerprint of the actual mapped bytes (sample first 16 triangles).
    uint32_t hash = 2166136261u;
    const unsigned int sampleCount = written < 16u ? written : 16u;
    for (unsigned int i = 0; i < sampleCount; ++i) {
        const auto* b = reinterpret_cast<const unsigned char*>(&dst[i]);
        for (unsigned int j = 0; j < sizeof(Gxm25HTriangle); ++j)
            hash = (hash ^ b[j]) * 16777619u;
    }
    hash = (hash ^ written) * 16777619u;
    if (frame > 1u && hash != previousHash) ++changes;
    previousHash = hash;

    if (!(frame <= 8ull || frame == 16ull || frame == 32ull ||
          frame == 64ull || (frame % 120ull) == 0ull))
        return mapped;

    std::FILE* f = std::fopen("ux0:/data/gxm25h_write256.txt", headerWritten ? "a" : "w");
    if (!f) return mapped;
    if (!headerWritten) {
        std::fprintf(f, "GXM25H WRITE_256: CPU->mapped GPU bytes; NO native draw; vitaGL renderer\n");
        std::fprintf(f, "MAP_BYTES=%u TRI_CAP=%u TRI_SIZE=%u MAX_WRITE_BYTES=%u\n",
                     kMapBytes, kTriangleCap, (unsigned int)sizeof(Gxm25HTriangle),
                     kTriangleCap * (unsigned int)sizeof(Gxm25HTriangle));
        std::fprintf(f, "FRAME ALLOC_OK BASE_OK MAP_OK ERR_ALLOC ERR_BASE ERR_MAP PREPARED WRITTEN REMAIN HASH CHANGES WRITE_US AVG_US MAX_US\n");
    }
    const int line = std::fprintf(f, "%llu %d %d %d %08X %08X %08X %u %u %u %08X %u %llu %llu %llu\n",
        frame, allocRc == 0 && memUid >= 0 ? 1 : 0,
        gpuBase ? 1 : 0, mapped ? 1 : 0,
        (unsigned int)allocRc, (unsigned int)baseRc, (unsigned int)mapRc,
        available, written, remaining, hash, changes, writeUs,
        measuredFrames ? totalWriteUs / measuredFrames : 0ull, maxWriteUs);
    if (std::fclose(f) == 0 && line > 0) headerWritten = true;
    return mapped;
}
