#pragma once

#ifdef __vita__

#include <cstdio>
#include "hw/pvr/ta_ctx.h"

static inline bool gxm11_valid(
    const rend_context& r,
    const PolyParam& p,
    int nv, int ni)
{
    if (p.count < 3 || p.count > 96)
        return false;

    if (p.first > (u32)ni ||
        p.count > (u32)ni - p.first)
        return false;

    for (u32 i = 0; i < p.count; ++i)
    {
        if (r.idx.head()[p.first + i] >= (u32)nv)
            return false;
    }

    return true;
}

static inline void gxmCaptureScene11(
    TA_context* ctx, bool parsed)
{
    static bool captured = false;

    if (captured || !parsed || !ctx)
        return;

    const rend_context& r = ctx->rend;

    if (r.isRTT)
        return;

    const int nv = r.verts.used();
    const int ni = r.idx.used();

    const PolyParam* lists[3] = {
        r.global_param_op.head(),
        r.global_param_pt.head(),
        r.global_param_tr.head()
    };

    const int counts[3] = {
        r.global_param_op.used(),
        r.global_param_pt.used(),
        r.global_param_tr.used()
    };

    if (nv < 64 || ni < 64 ||
        counts[0] + counts[1] + counts[2] < 16)
        return;

    int valid = 0;

    for (int kind = 0; kind < 3; ++kind)
    {
        for (int i = 0; i < counts[kind]; ++i)
        {
            if (gxm11_valid(r, lists[kind][i], nv, ni))
            {
                ++valid;
                if (valid >= 12)
                    break;
            }
        }
        if (valid >= 12)
            break;
    }

    if (valid < 12)
        return;

    std::FILE* f = std::fopen(
        "ux0:/data/gxm_pvr_scene11.txt", "w");

    if (!f)
        return;

    std::fprintf(f, "PVR_SCENE_V1\n");
    std::fprintf(f, "COUNTS %d %d %d %d %d\n",
        nv, ni, counts[0], counts[1], counts[2]);

    int written = 0;

    for (int kind = 0;
         kind < 3 && written < 48; ++kind)
    {
        for (int i = 0;
             i < counts[kind] && written < 48; ++i)
        {
            const PolyParam& p = lists[kind][i];

            if (!gxm11_valid(r, p, nv, ni))
                continue;

            std::fprintf(f,
                "POLY %d %d %u %u %u %u %u %u\n",
                kind, i, p.first, p.count,
                p.pcw.full, p.tsp.full,
                p.tcw.full, p.isp.full);

            for (u32 j = 0; j < p.count; ++j)
            {
                u32 idx = r.idx.head()[p.first + j];
                const Vertex& v = r.verts.head()[idx];

                std::fprintf(f,
                    "VERT %u %.9g %.9g %.9g "
                    "%.9g %.9g %u %u %u %u\n",
                    idx,
                    v.x, v.y, v.z,
                    v.u, v.v,
                    (unsigned)v.col[0],
                    (unsigned)v.col[1],
                    (unsigned)v.col[2],
                    (unsigned)v.col[3]);
            }

            ++written;
        }
    }

    std::fprintf(f, "END %d\n", written);

    // Une seule capture par lancement.
    // Evite les écritures répétées sur la carte mémoire.
    captured = true;
    std::fclose(f);
}

#endif
