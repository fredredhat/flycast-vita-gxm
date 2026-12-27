#pragma once

// GXM19: pre-backend, zero-copy Flycast -> sceGxm bridge probe.
// All pointers are borrowed and must NOT outlive this function call.
// No sceGxm initialization or drawing happens here; vitaGL stays active.

#ifdef __vita__
#include <cstdio>
#include <cstring>
#include "hw/pvr/ta_ctx.h"

struct Gxm19FrameView {
    const Vertex* verts;
    const u32* indices;
    const PolyParam* opaque;
    const PolyParam* punch;
    const PolyParam* translucent;
    int vertexCount;
    int indexCount;
    int opaqueCount;
    int punchCount;
    int translucentCount;
    bool isRTT;
};

static inline u32 gxm19Mix(u32 h, u32 word) {
    return (h ^ word) * 16777619u;
}

static inline u32 gxm19FloatBits(float v) {
    u32 bits = 0;
    static_assert(sizeof(bits) == sizeof(v), "float size unsupported");
    std::memcpy(&bits, &v, sizeof(bits));
    return bits;
}

static inline u32 gxm19GeometryHash(const Gxm19FrameView& f) {
    u32 h = 2166136261u;
    h = gxm19Mix(h, (u32)f.vertexCount);
    h = gxm19Mix(h, (u32)f.indexCount);
    h = gxm19Mix(h, (u32)f.opaqueCount);
    h = gxm19Mix(h, (u32)f.translucentCount);

    // Sample at most 32 vertices distributed across this frame.
    // Do not copy the frame or retain pointers into Flycast memory.
    if (f.verts && f.vertexCount > 0) {
        const int n = f.vertexCount < 32 ? f.vertexCount : 32;
        for (int i = 0; i < n; ++i) {
            const int j = (int)((unsigned long long)i * (unsigned long long)f.vertexCount / (unsigned long long)n);
            const Vertex& v = f.verts[j];
            h = gxm19Mix(h, gxm19FloatBits(v.x));
            h = gxm19Mix(h, gxm19FloatBits(v.y));
            h = gxm19Mix(h, gxm19FloatBits(v.z));
            h = gxm19Mix(h, gxm19FloatBits(v.u));
            h = gxm19Mix(h, gxm19FloatBits(v.v));
        }
    }

    // Sample PVR rendering state. Changes imply new texture/state groups.
    if (f.opaque && f.opaqueCount > 0) {
        const int n = f.opaqueCount < 32 ? f.opaqueCount : 32;
        for (int i = 0; i < n; ++i) {
            const int j = (int)((unsigned long long)i * (unsigned long long)f.opaqueCount / (unsigned long long)n);
            const PolyParam& p = f.opaque[j];
            h = gxm19Mix(h, p.first);
            h = gxm19Mix(h, p.count);
            h = gxm19Mix(h, p.pcw.full);
            h = gxm19Mix(h, p.tsp.full);
            h = gxm19Mix(h, p.tcw.full);
        }
    }
    return h;
}

// Eventually this is where a native backend can consume each decoded frame.
// For GXM19 we only validate the synchronous frame-view handshake and
// write a sparse diagnostic. Rendering remains exclusively with vitaGL.
static inline void gxm19ConsumeLiveFrame(const Gxm19FrameView& f) {
    static unsigned long long liveFrames = 0;
    static unsigned reports = 0;
    static bool wroteHeader = false;
    static u32 previousHash = 0;
    static unsigned changes = 0;
    ++liveFrames;

    if (!f.verts || !f.indices || f.vertexCount < 1 || f.indexCount < 3)
        return;

    const u32 hash = gxm19GeometryHash(f);
    if (liveFrames > 1 && hash != previousHash)
        ++changes;
    previousHash = hash;

    // One short append every 60 non-RTT frames, at most 120 lines total.
    // Keep the Vita's storage and frame time impact very small.
    if ((liveFrames % 60u) != 0 || reports >= 120)
        return;

    std::FILE* out = std::fopen("ux0:/data/gxm19_live.txt", wroteHeader ? "a" : "w");
    if (!out)
        return;
    if (!wroteHeader)
        std::fprintf(out, "GXM19_LIVE_V1\nFRAME VERT IND OP PT TR HASH CHANGES\n");
    const int written = std::fprintf(out, "FRAME %llu %d %d %d %d %d %08X %u\n",
        liveFrames, f.vertexCount, f.indexCount, f.opaqueCount,
        f.punchCount, f.translucentCount, (unsigned)hash, changes);
    const int closed = std::fclose(out);
    if (written > 0 && closed == 0) {
        wroteHeader = true;
        ++reports;
    }
}

static inline void gxm19LiveBridge(TA_context* ctx, bool parsed) {
    if (!parsed || !ctx)
        return;
    const rend_context& r = ctx->rend;
    if (r.isRTT || r.isRenderFramebuffer)
        return;

    Gxm19FrameView view = {};
    view.verts = r.verts.head();
    view.indices = r.idx.head();
    view.opaque = r.global_param_op.head();
    view.punch = r.global_param_pt.head();
    view.translucent = r.global_param_tr.head();
    view.vertexCount = r.verts.used();
    view.indexCount = r.idx.used();
    view.opaqueCount = r.global_param_op.used();
    view.punchCount = r.global_param_pt.used();
    view.translucentCount = r.global_param_tr.used();
    view.isRTT = r.isRTT;
    gxm19ConsumeLiveFrame(view);
}
#endif
