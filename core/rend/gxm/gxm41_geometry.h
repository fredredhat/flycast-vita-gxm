#pragma once
// GXM41: decode live Flycast PowerVR geometry, without using vitaGL or creating GPU contexts.
// Deliberately independent of gxm25_gpu_bridge.h.
#include "hw/pvr/ta_ctx.h"
#include <cmath>
#include <cstdint>

struct Gxm41Vertex {
    float x, y, z;      // projected to Vita-friendly NDC (X/Y) + test depth
    float u, v;         // original PowerVR UV
    float rawZ;         // original decoded PVR reciprocal depth
    u32 color;          // original vertex color, packed RGBA bytes
};
struct Gxm41Triangle {
    uint16_t v[3]; uint16_t reserved;
    u32 tcw;            // key of the decoded texture state
    u32 tsp;            // texture/polygon state (sampler settings)
};
static_assert(sizeof(Gxm41Vertex) == 28, "GXM41 vertex ABI changed");
static_assert(sizeof(Gxm41Triangle) == 16, "GXM41 triangle ABI changed");

static const int GXM41_MAX_TRIANGLES = 16384;
static_assert(3*GXM41_MAX_TRIANGLES <= 65536, "PERF14 index range");
struct Gxm41Packet {
    Gxm41Vertex pool[3*GXM41_MAX_TRIANGLES];
    Gxm41Triangle triangles[GXM41_MAX_TRIANGLES];
    uint8_t textured[GXM41_MAX_TRIANGLES];
    uint8_t layer[GXM41_MAX_TRIANGLES];
    int count;
    int acceptedPolys;
    int degenerate;
    int rejected;
    int offscreen;
    int capacityReached;
};


static inline bool gxm41FiniteVertex(const Vertex& v) {
    return std::isfinite(v.x) && std::isfinite(v.y) &&
           std::isfinite(v.z);
}
static inline u32 gxm41PackColor(const Vertex& v) {
    return (u32)v.col[0] | ((u32)v.col[1] << 8) |
           ((u32)v.col[2] << 16) | ((u32)v.col[3] << 24);
}
static inline Gxm41Vertex gxm41Convert(const Vertex& src) {
    Gxm41Vertex dst = {};
    dst.x = src.x / 320.f - 1.f;
    dst.y = 1.f - src.y / 240.f;
    dst.z = 1.f - src.z;
    if (dst.z < 0.f) dst.z = 0.f;
    if (dst.z > 1.f) dst.z = 1.f;
    dst.u = src.u;
    dst.v = src.v;
    dst.rawZ = src.z;
    dst.color = gxm41PackColor(src);
    return dst;
}
static inline bool gxm41OutsideView(const Vertex& a, const Vertex& b, const Vertex& c) {
    return (a.x < 0.f && b.x < 0.f && c.x < 0.f) ||
           (a.x > 640.f && b.x > 640.f && c.x > 640.f) ||
           (a.y < 0.f && b.y < 0.f && c.y < 0.f) ||
           (a.y > 480.f && b.y > 480.f && c.y > 480.f);
}

// Called synchronously while 'r' is valid. No Flycast pointers are retained.
static inline void gxm41Prepare(const rend_context& r, Gxm41Packet& packet) {
    packet.count = packet.acceptedPolys = packet.degenerate = 0;
    packet.rejected = packet.offscreen = packet.capacityReached = 0;
    unsigned nextVertex=0;
    const int nv = r.verts.used();
    const int ni = r.idx.used();
    if (nv < 1 || ni < 3 || !r.verts.head() || !r.idx.head()) return;
    const Vertex* vs = r.verts.head();
    const u32* ix = r.idx.head();
    for (unsigned layer=0;layer<3;++layer) {
    const auto& list=layer==0?r.global_param_op:(layer==1?r.global_param_pt:r.global_param_tr);
    const PolyParam* poly=list.head();
    const int polys=list.used();
    if (!poly) continue;
    for (int p=layer==0?1:0;p<polys;++p) {
        const PolyParam& q = poly[p];
        if (q.count < 3) continue;
        if (q.first > (u32)ni || q.count > (u32)ni - q.first) {
            ++packet.rejected;
            continue;
        }
        ++packet.acceptedPolys;
        u32 lastAccepted=0; // local to this strip
        // PERF10: advance before any continue, including strip connectors.
        const u32* strip=ix+q.first;
        u32 left=strip[0],right=strip[1];
        for (u32 j = 2; j < q.count; ++j) {
            const u32 a=left,b=right,c=strip[j];
            if (j&1u) right=c;
            else left=c;
            // Only an emitted predecessor guarantees valid, distinct a and b.
            const bool shared=(lastAccepted+1u==j);
            if (c >= (u32)nv || (!shared && (a >= (u32)nv || b >= (u32)nv))) {
                ++packet.rejected; continue;
            }
            if (a == c || b == c ||
                (!shared && (a == b || !gxm41FiniteVertex(vs[a]) || !gxm41FiniteVertex(vs[b]))) ||
                !gxm41FiniteVertex(vs[c])) {
                ++packet.degenerate; continue;
            }
            const double area = (double)(vs[b].x-vs[a].x)*(vs[c].y-vs[a].y)
                              - (double)(vs[b].y-vs[a].y)*(vs[c].x-vs[a].x);
            if (!std::isfinite(area) || std::fabs(area) < 1e-5) {
                ++packet.degenerate; continue;
            }
            if (gxm41OutsideView(vs[a],vs[b],vs[c])) {
                ++packet.offscreen; continue;
            }
            if (packet.count >= GXM41_MAX_TRIANGLES) {
                packet.capacityReached = 1;
                return;
            }
            Gxm41Triangle& dst = packet.triangles[packet.count++];
            if (shared) {
                // Previous strip triangle was emitted. Respect alternating parity.
                const auto& prev=packet.triangles[packet.count-2];
                dst.v[0]=prev.v[(j&1u)?2:0];
                dst.v[1]=prev.v[(j&1u)?1:2];
            } else {
                dst.v[0]=uint16_t(nextVertex);
                packet.pool[nextVertex++]=gxm41Convert(vs[a]);
                dst.v[1]=uint16_t(nextVertex);
                packet.pool[nextVertex++]=gxm41Convert(vs[b]);
            }
            lastAccepted=j;
            dst.v[2]=uint16_t(nextVertex);
            packet.pool[nextVertex++]=gxm41Convert(vs[c]);
            dst.reserved=0;
            dst.tcw = q.tcw.full;
            dst.tsp = q.tsp.full;
            packet.textured[packet.count-1] = q.pcw.Texture;
            packet.layer[packet.count-1] = uint8_t(layer);
        }
        }
    }
}


