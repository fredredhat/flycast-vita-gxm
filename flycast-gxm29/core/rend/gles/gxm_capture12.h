#pragma once
#ifdef __vita__

#include <cstdio>
#include "hw/pvr/ta_ctx.h"

// Codes : 0=OK, 1=petit, 2=long,
//         3=plage invalide, 4=sommet invalide.
static inline int gxm12Reason(
    const rend_context& r,
    const PolyParam& p, int nv, int ni)
{
    if (p.count < 3)
        return 1;
    if (p.count > 96)
        return 2;
    if (p.first > (u32)ni ||
        p.count > (u32)ni - p.first)
        return 3;

    for (u32 j = 0; j < p.count; ++j)
    {
        if (r.idx.head()[p.first + j] >= (u32)nv)
            return 4;
    }
    return 0;
}

static inline void gxmCaptureScene12(
    TA_context* ctx, bool parsed)
{
    static bool diagDone = false;
    static bool sceneDone = false;

    if (!parsed || !ctx ||
        (diagDone && sceneDone))
        return;

    const rend_context& r = ctx->rend;

    if (r.isRTT || r.isRenderFramebuffer)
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

    const int total =
        counts[0] + counts[1] + counts[2];

    // Diagnostic du premier contexte complexe.
    if (!diagDone && nv >= 64 &&
        ni >= 64 && total >= 16)
    {
        std::FILE* f = std::fopen(
            "ux0:/data/gxm_pvr_diag12.txt", "w");

        if (f)
        {
            std::fprintf(f, "PVR_DIAG12_V1\n");
            std::fprintf(f,
                "COUNTS %d %d %d %d %d\n",
                nv, ni,
                counts[0], counts[1], counts[2]);

            for (int kind = 0; kind < 3; ++kind)
            {
                int reasons[5] = {0, 0, 0, 0, 0};

                for (int i = 0; i < counts[kind]; ++i)
                {
                    const PolyParam& p = lists[kind][i];
                    int reason = gxm12Reason(r, p, nv, ni);
                    ++reasons[reason];
                }

                std::fprintf(f,
                    "LIST %d TOTAL %d "
                    "VALID %d SMALL %d LONG %d "
                    "RANGE %d INDEX %d\n",
                    kind, counts[kind],
                    reasons[0], reasons[1],
                    reasons[2], reasons[3],
                    reasons[4]);

                // Exemples pour analyser les rejets.
                const int limit =
                    counts[kind] < 128 ?
                    counts[kind] : 128;

                for (int i = 0; i < limit; ++i)
                {
                    const PolyParam& p = lists[kind][i];
                    std::fprintf(f,
                        "DETAIL %d %d %u %u %d\n",
                        kind, i,
                        p.first, p.count,
                        gxm12Reason(r, p, nv, ni));
                }
            }

            if (std::fclose(f) == 0)
                diagDone = true;
        }
    }

    // Chercher une scène avec plusieurs opaques
    // réels, sans compter le fond réservé en OP[0].
    if (sceneDone || nv < 128 || ni < 128)
        return;

    int opaqueValid = 0;

    for (int i = 1; i < counts[0]; ++i)
    {
        if (gxm12Reason(
            r, lists[0][i], nv, ni) == 0)
            ++opaqueValid;
    }

    if (opaqueValid < 8)
        return;

    std::FILE* f = std::fopen(
        "ux0:/data/gxm_pvr_scene12.txt", "w");

    if (!f)
        return;

    std::fprintf(f, "PVR_SCENE12_V1\n");
    std::fprintf(f,
        "COUNTS %d %d %d %d %d\n",
        nv, ni,
        counts[0], counts[1], counts[2]);

    int written = 0;

    for (int kind = 0;
         kind < 3 && written < 64; ++kind)
    {
        int begin = (kind == 0) ? 1 : 0;

        for (int i = begin;
             i < counts[kind] && written < 64;
             ++i)
        {
            const PolyParam& p = lists[kind][i];

            if (gxm12Reason(r, p, nv, ni) != 0)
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
                    idx, v.x, v.y, v.z,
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

    if (std::fclose(f) == 0)
        sceneDone = true;
}

#endif
