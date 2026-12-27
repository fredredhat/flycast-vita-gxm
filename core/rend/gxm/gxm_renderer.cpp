#if defined(GXM_NEON01_VERTEX)
#include "../../gxm_neon01.h"
#endif
#include "rend/gxm/perf01.h"
#include <atomic>
#include <cstdio>
#include <psp2/ctrl.h>
#include "perf01.h"
#include "gxm_renderer.h"
#include "hw/pvr/ta.h"
#include "native/Graphics.h" // GXM41_C2B2_NATIVE_LIFECYCLE
#include <cstdio>
#include <cstdlib>
#include <cstdint>


// GXM41_LIVE100_NATIVE_V1: dynamically updated PowerVR triangle batch
#include <cstring>
#include <cstddef>
extern const SceGxmProgram gxm41_color_v_gxp_start;
extern const SceGxmProgram gxm41_color_f_gxp_start;
// GXM41_CLEAR_DIAG01
extern const SceGxmProgram clear_v_gxp_start;
extern const SceGxmProgram clear_f_gxp_start;
extern const SceGxmProgram texture_v_gxp_start;
extern const SceGxmProgram texture_f_gxp_start;
bool gxm08Decode(u32,u32,u32*,bool,u32&,Perf01::HashPass15&);
extern void gxm41WaitPending42();
namespace {
struct Live100Gpu {
    BasicVertex* vertices = nullptr;
    uint16_t* indices = nullptr;
    SceUID vertexUid = -1, indexUid = -1;
    SceGxmVertexProgram* vertexProgram = nullptr;
    SceGxmFragmentProgram* fragmentProgram = nullptr;
    // GXM41_Z02_CLEAR_BUFFERS: separate from the Dreamcast geometry buffers.
    ClearVertex* clearVertices = nullptr;
    uint16_t* clearIndices = nullptr;
    SceUID clearVertexUid = -1, clearIndexUid = -1;
    SceGxmVertexProgram* clearVertexProgram = nullptr;
    SceGxmFragmentProgram* clearFragmentProgram = nullptr;
    const SceGxmProgramParameter* wvp = nullptr;
    bool ready = false;
};
Live100Gpu live100;
constexpr int kLiveTriangles = GXM41_MAX_TRIANGLES;
constexpr int kLiveVertices = kLiveTriangles * 3;

struct Z08Slot {
    u32 tc=0, ts=0, hash=0;
    unsigned offset=0, area=0, age=0;
    bool pinned=false;
    bool valid=false;
    SceGxmTexture tex{};
};
struct Z08State {
    SceUID uid=-1;
    TextureVertex* uv=nullptr;
    u32* pixels=nullptr;
    SceGxmVertexProgram* vp=nullptr;
    SceGxmFragmentProgram* fp=nullptr;
    const SceGxmProgramParameter* wvp=nullptr;
    SceGxmFragmentProgram *alphaTex=nullptr,*alphaColor=nullptr;
    int counts[3]={};
    Z08Slot slots[64];
    unsigned limit=0, cursor=0;
    int full=0, tooBig=0, unsupported=0, batchLimit=0, badRead=0, noSlot=0;
    u32 example=0;
    int pal4=0, pal8=0, yuv=0;
    unsigned largest=0, maxW=0, maxH=0;
    int capacity=0, used=0, requested=0, missed=0, rc=0;
    unsigned frame=0, flags=0;
    int8_t which[kLiveTriangles];
};
static Z08State z6;
static void z08Init(Graphics* g) {
    static_assert(sizeof(TextureVertex)*kLiveVertices<=1048576u,"UV allocation");
    const int sizes[]={48,32,24,16,8,4};
    for (int cap:sizes) {
        unsigned bytes=1048576u+262144u*cap;
        SceUID uid=sceKernelAllocMemBlock("gxm41_uv",SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW,bytes,nullptr);
        if (uid<0) { z6.rc=uid; continue; }
        void* base=nullptr;
        z6.rc=sceKernelGetMemBlockBase(uid,&base);
        if (!z6.rc && base) z6.rc=sceGxmMapMemory(base,bytes,SCE_GXM_MEMORY_ATTRIB_READ);
        if (!base || z6.rc) { sceKernelFreeMemBlock(uid); continue; }
        z6.uid=uid;
        z6.uv=static_cast<TextureVertex*>(base);
        z6.pixels=static_cast<u32*>(base)+262144;
        const auto vid=g->patcherRegisterProgram(&texture_v_gxp_start);
        const auto fid=g->patcherRegisterProgram(&texture_f_gxp_start);
        SceGxmVertexAttribute a[2]={};
        a[0].format=SCE_GXM_ATTRIBUTE_FORMAT_F32; a[0].componentCount=3;
        a[1].format=SCE_GXM_ATTRIBUTE_FORMAT_F32; a[1].componentCount=2;
        a[1].offset=offsetof(TextureVertex,u);
        g->patcherSetProgramCreationParams(GXM_TEXTURE_INDEX_16BIT);
        z6.vp=g->patcherCreateVertexProgram(vid,a,2,"aPosition","aTexcoord");
        z6.fp=g->patcherCreateFragmentProgram(fid,vid);
        z6.alphaTex=g->z08Blend(fid,vid);
        z6.wvp=sceGxmProgramFindParameterByName(&texture_v_gxp_start,"wvp");
        if (z6.vp && z6.fp && z6.wvp) { z6.capacity=64; z6.limit=65536u*cap; }
        else z6.rc=-1;
        break;
    }
    if (FILE* f=fopen("ux0:/data/gxm41_z08.txt","a")) {
        fprintf(f,"texture slots=%d poolKiB=%u init=%08X textureWvp=%d\n",z6.capacity,z6.limit/256u,unsigned(z6.rc),int(z6.wvp!=nullptr));
        fclose(f);
    }
}
// PERF02. Only unpinned entries can be recycled before drawing.
static bool perf02Repack=false;
static int perf02Last=-1;
static int perf02Allocate(unsigned area) {
    for (;;) {
        int freeIndex=-1, oldest=-1;
        for (int i=0;i<z6.capacity;++i) {
            const auto& e=z6.slots[i];
            if (!e.valid) { freeIndex=i; continue; }
            if (!e.pinned && (oldest<0 || e.age>z6.slots[oldest].age)) oldest=i;
        }
        if (freeIndex>=0) {
            unsigned pos=0;
            while (pos<=z6.limit-area) {
                unsigned next=pos;
                for (const auto& e:z6.slots)
                    if (e.valid && e.offset<pos+area && e.offset+e.area>next)
                        next=e.offset+e.area;
                if (next==pos) {
                    z6.slots[freeIndex].offset=pos;
                    return freeIndex;
                }
                pos=next;
            }
        }
        if (oldest<0) { perf02Repack=true; return -1; }
        z6.slots[oldest].valid=false;
    }
}
static int z08Slot(u32 ts,u32 tc,unsigned layer,Perf01::HashPass15& pass) {
    ts &= 63u|(15u<<15)|(layer?(1u<<19):0u);
    ts |= layer<<30;
    if (perf02Last>=0) {
        const auto& e=z6.slots[perf02Last];
        if (e.tc==tc && e.ts==ts) return perf02Last;
    }
    // GUI02: a hint only. Slot validity, full keys and pin rules still apply.
    // No pointers retained. Evictions, repacks and collisions fall back to GUI01.
    static unsigned char hints02[256]={};
    const u32 mixed02=(tc ^ (tc>>16) ^ (ts*0x85ebca6bu))*0x9e3779b1u;
    auto& hint02=hints02[mixed02>>24];
    int index=-1;
    const int guess02=hint02;
    if (guess02<z6.capacity) {
        const auto& candidate02=z6.slots[guess02];
        if (candidate02.valid && candidate02.tc==tc && candidate02.ts==ts)
            index=guess02;
    }
    if (index<0) {
        for (int j=0;j<z6.capacity;++j) {
            const auto& e=z6.slots[j];
            if (e.valid && e.tc==tc && e.ts==ts) {
                index=j; break;
            }
        }
    }
    if (index>=0 && z6.slots[index].pinned) {
        hint02=static_cast<unsigned char>(index);
        perf02Last=index;
        return index;
    }
    TSP t{}; t.full=ts;
    TCW c{}; c.full=tc;
    const unsigned w=8u<<t.TexU, h=c.MipMapped?w:(8u<<t.TexV);
    const bool yuv=c.PixelFmt==PixelYUV && c.ScanOrder && !c.MipMapped && !c.VQ_Comp;
    if (!yuv && c.PixelFmt!=PixelPal4 && c.PixelFmt!=PixelPal8 &&
        ((c.PixelFmt!=Pixel565 && c.PixelFmt!=Pixel1555 && c.PixelFmt!=Pixel4444) ||
        (c.ScanOrder && (c.StrideSel || c.VQ_Comp || c.MipMapped)))) {
        return -1;
    }
    if (w*h>1048576u) return -1;
    if (z6.used>=z6.capacity) return -1;
    // Dimensions are multiples of 8. Every start is aligned to 256 bytes.
    if (w*h>z6.limit-z6.cursor) return -1;
    const bool same=index>=0;
    if (!same) index=perf02Allocate(w*h);
    if (index<0) return -1;
    Z08Slot& s=z6.slots[index];
    u32* pixels=z6.pixels+s.offset;
    if (!gxm08Decode(ts,tc,pixels,same,s.hash,pass)) {
        s.valid=false; return -1;
    }
    if (!same) {
        s.valid=false;
        int rc=sceGxmTextureInitLinear(&s.tex,pixels,SCE_GXM_TEXTURE_FORMAT_U8U8U8U8_ABGR,w,h,0);
        if (!rc) rc=sceGxmTextureSetMinFilter(&s.tex,SCE_GXM_TEXTURE_FILTER_POINT);
        if (!rc) rc=sceGxmTextureSetMagFilter(&s.tex,SCE_GXM_TEXTURE_FILTER_POINT);
        if (!rc) rc=sceGxmTextureSetUAddrMode(&s.tex,t.ClampU?SCE_GXM_TEXTURE_ADDR_CLAMP:
                                   t.FlipU?SCE_GXM_TEXTURE_ADDR_MIRROR:SCE_GXM_TEXTURE_ADDR_REPEAT);
        if (!rc) rc=sceGxmTextureSetVAddrMode(&s.tex,t.ClampV?SCE_GXM_TEXTURE_ADDR_CLAMP:
                                   t.FlipV?SCE_GXM_TEXTURE_ADDR_MIRROR:SCE_GXM_TEXTURE_ADDR_REPEAT);
        if (rc) { z6.rc=rc; return -1; }
        s.ts=ts; s.tc=tc; s.valid=true;
    }
    s.area=w*h; s.age=0; s.pinned=true;
    z6.cursor+=s.area;
    ++z6.used;
    hint02=static_cast<unsigned char>(index);
    perf02Last=index;
    return index;
}
static void perf02Pass(const Gxm41Packet& p) {
    Perf01::HashPass15 pass;
    static unsigned sequence18=0;
    pass.sequence18=++sequence18;
    perf02Last=-1;
    perf02Repack=false;
    z6.cursor=0;
    z6.used=0;
    int runs=0, prev=-2;
    for (int i=0;i<p.count;++i) {
        const unsigned layer=p.layer[i];
        int j=-1;
        if (p.textured[i]) {
            const auto& tri=p.triangles[i];
            bool ok=runs<(layer?383:191);
            for (auto id:tri.v) {
                const auto& v=p.pool[id];
                if (!std::isfinite(v.u) || !std::isfinite(v.v)) ok=false;
            }
            if (ok) j=z08Slot(tri.tsp,tri.tcw,layer,pass);
            if (perf02Repack) return;
        }
        if (layer && ((p.textured[i] && (j<0 || !z6.alphaTex)) ||
                       (!p.textured[i] && !z6.alphaColor) || runs>=383)) j=-2;
        if (j!=prev) { ++runs; prev=j; }
        z6.which[i]=int8_t(j);
        // PERF16. Only extend a successful run below the original batch cap.
        // Same slot is pinned. No state or source data survives this pass.
        if (j<0 || runs>=(layer?383:191)) continue;
        const auto& first16=p.triangles[i];
        while (i+1<p.count && p.layer[i+1]==layer && p.textured[i+1]) {
            const auto& next=p.triangles[i+1];
            if (next.tcw!=first16.tcw || next.tsp!=first16.tsp) break;
            const auto& prior=p.triangles[i];
            bool valid=true;
            for (unsigned k=0;k<3;++k) {
                const auto id=next.v[k];
                // In a strip, the first two indices often repeat.
                if (k<2 && (id==prior.v[k] || id==prior.v[2])) continue;
                const auto& v=p.pool[id];
                if (!std::isfinite(v.u) || !std::isfinite(v.v)) { valid=false; break; }
            }
            if (!valid) break;
            z6.which[++i]=int8_t(j);
        }
    }
}
static void z08Prepare(const Gxm41Packet& p) {
    for (auto& e:z6.slots) {
        e.pinned=false;
        if (e.valid && e.age<0xffffffffu) ++e.age;
    }
    perf02Pass(p);
    if (perf02Repack) {
        // Fragmentation only. Restart before submission with a contiguous pool.
        for (auto& e:z6.slots) e.valid=e.pinned=false;
        perf02Pass(p);
    }
}

bool live100Init() {
    Graphics* g = Graphics::getInstance();
    // Z08: one CDRAM block, released only via vertexUid.
    static_assert(kLiveVertices <= 65536, "16-bit indices");
    constexpr unsigned vb = sizeof(BasicVertex)*(kLiveVertices+20);
    constexpr unsigned bytes = (vb + sizeof(uint16_t)*kLiveVertices + 262143u) & ~262143u;
    static_assert(vb % 16 == 0, "index alignment");
    // GUI04 uses only existing mapped padding, after the immutable identity indices.
    static_assert(kLiveVertices % 8 == 0, "GUI04 alignment");
    static_assert(vb + sizeof(uint16_t)*(kLiveVertices + 4*kLiveTriangles) <= bytes,
                  "GUI04 index scratch exceeds mesh allocation");
    SceUID id = sceKernelAllocMemBlock("gxm41_mesh", SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW, bytes, nullptr);
    void* base = nullptr;
    int rc = id < 0 ? id : sceKernelGetMemBlockBase(id, &base);
    const bool haveBase = rc==0 && base!=nullptr;
    if (haveBase) rc = sceGxmMapMemory(base, bytes, SCE_GXM_MEMORY_ATTRIB_READ);
    if (FILE* out = fopen("ux0:/data/gxm41_z08.txt","w")) {
        fprintf(out,"mesh bytes=%u uid=%08X base=%p stage=%s rc=%08X\n",bytes,
                (unsigned)id,base,id<0?"ALLOC":(haveBase?"MAP":"BASE"),(unsigned)rc);
        fclose(out);
    }
    if (!haveBase || rc!=0) {
        if (id>=0) sceKernelFreeMemBlock(id);
        return false;
    }
    live100.vertexUid = id;
    live100.indexUid = -1;
    live100.vertices = static_cast<BasicVertex*>(base);
    // PERF46: six clear vertices, two padding slots and twelve border vertices.
    auto* quad=live100.vertices+kLiveVertices;
    constexpr float xy[6][2]={{-1,-1},{1,-1},{1,1},{-1,-1},{1,1},{-1,1}};
    for (int i=0;i<6;++i) {
        quad[i].x=xy[i][0]; quad[i].y=xy[i][1];
        quad[i].z=0.0f; quad[i].color=COLOR_BLACK;
    }
    constexpr float edge46=726.0f/960.0f;
    for(int i=0;i<6;++i) {
        quad[8+i]=quad[i];
        quad[14+i]=quad[i];
        quad[8+i].x=xy[i][0]<0 ? -1.f : -edge46;
        quad[14+i].x=xy[i][0]<0 ? edge46 : 1.f;
    }
    live100.indices = reinterpret_cast<uint16_t*>(static_cast<unsigned char*>(base)+vb);

    // GXM41_Z02_CLEAR_ALLOC: full-screen triangle, Z=1 in the clear shader.
    live100.clearVertices = static_cast<ClearVertex*>(g->allocGraphicsMem(
        SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE,
        3 * sizeof(ClearVertex), 4,
        SCE_GXM_MEMORY_ATTRIB_READ, &live100.clearVertexUid));
    live100.clearIndices = static_cast<uint16_t*>(g->allocGraphicsMem(
        SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE,
        3 * sizeof(uint16_t), 2,
        SCE_GXM_MEMORY_ATTRIB_READ, &live100.clearIndexUid));
    if (!live100.clearVertices || !live100.clearIndices) return false;
    live100.clearVertices[0].x = -1.0f;
    live100.clearVertices[0].y = -1.0f;
    live100.clearVertices[1].x =  3.0f;
    live100.clearVertices[1].y = -1.0f;
    live100.clearVertices[2].x = -1.0f;
    live100.clearVertices[2].y =  3.0f;
    live100.clearIndices[0] = 0;
    live100.clearIndices[1] = 1;
    live100.clearIndices[2] = 2;
    for (unsigned i=0;i<kLiveVertices;++i) live100.indices[i] = static_cast<uint16_t>(i);
    const auto vertexId = g->patcherRegisterProgram(&gxm41_color_v_gxp_start);
    const auto fragmentId = g->patcherRegisterProgram(&gxm41_color_f_gxp_start);
    SceGxmVertexAttribute attrs[2] = {};
    attrs[0].streamIndex=0; attrs[0].offset=0;
    attrs[0].format=SCE_GXM_ATTRIBUTE_FORMAT_F32; attrs[0].componentCount=3;
    attrs[1].streamIndex=0; attrs[1].offset=offsetof(BasicVertex,color);
    attrs[1].format=SCE_GXM_ATTRIBUTE_FORMAT_U8N; attrs[1].componentCount=4;
    g->patcherSetProgramCreationParams(GXM_BASIC_INDEX_16BIT);
    live100.vertexProgram = g->patcherCreateVertexProgram(vertexId, attrs, 2, "aPosition", "aColor");
    live100.fragmentProgram = g->patcherCreateFragmentProgram(fragmentId, vertexId);

    // Programme d'effacement provenant de GXM39.
    const auto clearVid = g->patcherRegisterProgram(&clear_v_gxp_start);
    const auto clearFid = g->patcherRegisterProgram(&clear_f_gxp_start);

    SceGxmVertexAttribute clearAttr[1] = {};
    clearAttr[0].streamIndex = 0;
    clearAttr[0].offset = 0;
    clearAttr[0].format = SCE_GXM_ATTRIBUTE_FORMAT_F32;
    clearAttr[0].componentCount = 2;

    g->patcherSetProgramCreationParams(GXM_CLEAR_INDEX_16BIT);
    live100.clearVertexProgram = g->patcherCreateVertexProgram(
        clearVid, clearAttr, 1, "aPosition");
    live100.clearFragmentProgram = g->patcherCreateFragmentProgram(
        clearFid, clearVid);

    FILE* diag = fopen("ux0:/data/gxm41_clear_diag.txt", "w");
    if (diag) {
        fprintf(diag, "CLEAR_VERTEX=%p CLEAR_FRAGMENT=%p\n",
                live100.clearVertexProgram,
                live100.clearFragmentProgram);
        fclose(diag);
    }
    live100.wvp = sceGxmProgramFindParameterByName(&gxm41_color_v_gxp_start, "wvp");
    live100.ready = live100.vertexProgram && live100.fragmentProgram;
    if (live100.ready) {
        z08Init(g);
        z6.alphaColor=g->z08Blend(fragmentId,vertexId);
    }
    return live100.ready;
}
void live100Term() {
    Graphics* g=Graphics::getInstance();
    if (z6.uid>=0) g->freeGraphicsMem(z6.uid);
    z6=Z08State{};
    if (live100.vertexUid >= 0) g->freeGraphicsMem(live100.vertexUid);
    if (live100.indexUid >= 0) g->freeGraphicsMem(live100.indexUid);
    // GXM41_Z02_CLEAR_FREE
    if (live100.clearVertexUid >= 0) g->freeGraphicsMem(live100.clearVertexUid);
    if (live100.clearIndexUid >= 0) g->freeGraphicsMem(live100.clearIndexUid);
    live100 = Live100Gpu{};
}
// GXM41_Z02_DEPTH_CLEAR: same clearing sequence as the working GXM-DEPTH test.
bool live100ClearDepth() {
    if (!live100.ready || !live100.clearVertexProgram ||
        !live100.clearFragmentProgram || !live100.clearVertices ||
        !live100.clearIndices) return false;

    Graphics* g = Graphics::getInstance();
    g->patcherSetVertexProgram(live100.clearVertexProgram);
    g->patcherSetFragmentProgram(live100.clearFragmentProgram);

    void* vertexUniforms = nullptr;
    void* fragmentUniforms = nullptr;
    if (g->reserveVertexUniforms(&vertexUniforms) != 0) return false;
    if (g->reserveFragmentUniforms(&fragmentUniforms) != 0) return false;

    g->patcherSetVertexStream(0, live100.clearVertices);
    return g->drawZ03(SCE_GXM_PRIMITIVE_TRIANGLES, SCE_GXM_INDEX_FORMAT_U16,
                     live100.clearIndices, 3) == 0;
}

// PERF12: startScene sets LESS_EQUAL, depth background 1 and writes off.
static bool perf12Black(Graphics* g, bool borders46=false) {
    g->patcherSetVertexProgram(live100.vertexProgram);
    g->patcherSetFragmentProgram(live100.fragmentProgram);
    void* buf=nullptr;
    if (g->reserveVertexUniforms(&buf)) return false;
    if (live100.wvp) {
        static const float identity[16]={1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
        if (!buf || sceGxmSetUniformDataF(buf,live100.wvp,0,16,identity)) return false;
    }
    if (g->reserveFragmentUniforms(&buf)) return false;
    g->patcherSetVertexStream(0,live100.vertices+kLiveVertices+(borders46?8:0));
    return g->drawZ03(SCE_GXM_PRIMITIVE_TRIANGLES,SCE_GXM_INDEX_FORMAT_U16,
                      live100.indices,borders46?12:6)==0;
}
// GUI04: gxm41Prepare appends either 3 vertices or 1 shared-strip tip.
// The first two IDs can be nonconsecutive after a strip restart.
// Subsequent triangles reuse only preceding IDs or append newer ones.
static const uint16_t* packTexture04(const Gxm41Packet& p,int first,int end,
                                      TextureVertex* out,uint16_t* identity) {
    const unsigned n04=unsigned(end-first);
    if (n04>=4u) {
        const auto& start04=p.triangles[first].v;
        const unsigned base04=start04[0]<start04[1]?start04[0]:start04[1];
        const unsigned count04=unsigned(p.triangles[end-1].v[2])+1u-base04;
        // At most 2 vertices + 3 U16 indices per triangle vs 3 vertices.
        if (count04<=2u*n04 && base04+count04<=unsigned(kLiveVertices)
            && base04<unsigned(kLiveVertices)) {
            // Four U16 slots per triangle. Rounding up skips at most four
            // slots, covered by the minimum run length. No draws overlap.
            uint16_t* indices04=identity+kLiveVertices+((4u*unsigned(first)+7u)&~7u);
            auto* dst04=indices04;
            for (int i=first;i<end;++i) {
                const auto& ids=p.triangles[i].v;
                *dst04++=uint16_t(ids[0]-base04);
                *dst04++=uint16_t(ids[1]-base04);
                *dst04++=uint16_t(ids[2]-base04);
            }
            const auto* src04=p.pool+base04;
#ifdef GXM_NEON01_VERTEX
            gxm_neon01::vertices(src04,out,count04);
#else
            for (unsigned k=0;k<count04;++k) {
                const auto& v=src04[k];
                out[k]=TextureVertex{v.x,v.y,v.z,v.u,v.v};
            }
#endif
            return indices04;
        }
    }
    for (int i=first;i<end;++i)
        for (auto id:p.triangles[i].v) {
            const auto& v=p.pool[id];
            *out++=TextureVertex{v.x,v.y,v.z,v.u,v.v};
        }
    return identity;
}
bool live100Draw(const Gxm41Packet& p) {
    Graphics* g = Graphics::getInstance();
    if (!live100.ready) return false;
    const int n = p.count < kLiveTriangles ? p.count : kLiveTriangles;
    const bool cleared=perf12Black(g);
    if (!cleared) return false;
    if (n<=0) return true;
    g->setGameViewport44(); // After the full-screen clear, before all game layers.
    int sent[3]={};
    // PERF40: scoped to this draw loop, after the clear.
    SceGxmVertexProgram* activeVP40=nullptr;
    SceGxmFragmentProgram* activeFP40=nullptr;
    auto bind40=[&](SceGxmVertexProgram* vp, SceGxmFragmentProgram* fp) {
        if (vp && fp && vp==activeVP40 && fp==activeFP40) return;
        g->patcherSetVertexProgram(vp);
        g->patcherSetFragmentProgram(fp);
        activeVP40=vp;
        activeFP40=fp;
    };
    auto report=[](int err){ return err==0; };
    g->setDepthMode(SCE_GXM_DEPTH_FUNC_LESS_EQUAL);
    for (int first=0;first<n;) {
        const int j=z6.which[first];
        int end=first+1;
        const unsigned layer=p.layer[first];
        while (end<n && z6.which[end]==j && p.layer[end]==layer) ++end;
        if (j==-2) { first=end; continue; }
        if (layer && !sent[1] && !sent[2]) g->z08OverlayDepth();
        bool textured=j>=0;
        if (textured) {
            bind40(z6.vp,layer?z6.alphaTex:z6.fp);
            int rc=g->setFragmentTexture(&z6.slots[j].tex);
            if (rc) { activeVP40=nullptr; activeFP40=nullptr; z6.rc=rc; textured=false; if (layer) { first=end; continue; } }
        }
        if (!textured) {
            bind40(live100.vertexProgram,layer?z6.alphaColor:live100.fragmentProgram);
        }
        void* buf=nullptr;
        int rc=g->reserveVertexUniforms(&buf);
        const auto* matrix=textured?z6.wvp:live100.wvp;
        if (!rc && matrix) {
            static const float identity[16]={1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
            rc=buf?sceGxmSetUniformDataF(buf,matrix,0,16,identity):-1;
        }
        if (!rc) rc=g->reserveFragmentUniforms(&buf);
        if (rc) return report(rc);
        // PERF05: fill only the stream consumed by this draw, after binding.
        const uint16_t* drawIndices04=live100.indices;
        if (textured) {
            drawIndices04=packTexture04(p,first,end,z6.uv+3*first,live100.indices);
        } else {
            auto* out=live100.vertices+3*first;
            for (int i=first;i<end;++i) {
                const auto& tri=p.triangles[i];
                const u32 mask=(layer && !(tri.tsp&(1u<<20)))?0xff000000u:0u;
                for (auto id:tri.v) {
                    const auto& v=p.pool[id];
                    out->x=v.x; out->y=v.y; out->z=v.z;
                    out->color=v.color|mask;
                    ++out;
                }
            }
        }
        const void* verts=textured?static_cast<const void*>(z6.uv+3*first):
                                  static_cast<const void*>(live100.vertices+3*first);
        g->patcherSetVertexStream(0,verts);
        rc=g->drawZ03(SCE_GXM_PRIMITIVE_TRIANGLES,SCE_GXM_INDEX_FORMAT_U16,
                      drawIndices04,unsigned(3*(end-first)));
        if (rc) return report(rc);
        sent[layer]+=end-first;
        first=end;
    }
    g->setBorders46();
    return perf12Black(g,true);

}
}

// GXM41-C1: REAL-TIME Dreamcast geometry is now owned by the selected
// Flycast renderer. This stage deliberately does NOT initialize sceGxm:
// the startup code still initializes vitaGL for the menu.

static uint32_t gxm41FrameHash(const Gxm41Packet& packet)
{
    uint32_t hash = 2166136261u;
    const int count = packet.count < 16 ? packet.count : 16;
    for (int i = 0; i < count; ++i) {
        const auto& tri=packet.triangles[i];
        auto add=[&](const void* ptr,unsigned n) {
            const auto* bytes=static_cast<const unsigned char*>(ptr);
            for (unsigned j=0;j<n;++j) hash=(hash^bytes[j])*16777619u;
        };
        for (auto id:tri.v) add(&packet.pool[id],sizeof(Gxm41Vertex));
        add(&tri.tcw,sizeof(tri.tcw));
        add(&tri.tsp,sizeof(tri.tsp));
    }
    return (hash ^ static_cast<uint32_t>(packet.count)) * 16777619u;
}

bool GXMRenderer::Init()
{
    currentContext = nullptr;
    packet = nullptr;
    decodedFrames = changedFrames = 0;
    haveFrameHash = false;
#if defined(GXM41_NATIVE_GPU)
    // Only enable after the vitaGL startup AND ImGui present path are removed.
    // Do not initialize two independent sceGxm owners on the same Vita display.
    // GXM41_GPU_TRACE_V1
    auto gpuTrace = [](const char* msg) {
        FILE* f = fopen("ux0:/data/gxm41_gpu_init.txt", "a");
        if (f) {
            fputs(msg, f);
            fputc(10, f);
            fclose(f);
        }
    };

    gpuTrace("G01 before initGraphics");
    if (!Graphics::getInstance()->initGraphics()) return false;
    gpuTrace("G02 after initGraphics");

    gpuTrace("G03 before live100Init");
    if (!live100Init()) {
        gpuTrace("G04 live100Init FAILED");
        live100Term();
        Graphics::getInstance()->shutdownGraphics();
        return false;
    }
    gpuTrace("G05 live100Init OK");
#endif
    initialized = true;
    return true;
}

void GXMRenderer::Resize(int width, int height)
{
    (void)width;
    (void)height;
}

void GXMRenderer::Term()
{
#if defined(GXM41_NATIVE_GPU)
    if (initialized) gxm41WaitPending42();
#endif
    std::free(packet);
    packet = nullptr;
#if defined(GXM41_NATIVE_GPU)
    if (initialized) {
        live100Term();
        Graphics::getInstance()->shutdownGraphics();
    }
#endif
    currentContext = nullptr;
    initialized = false;
}

bool GXMRenderer::Process(TA_context* ctx)
{
    if (!initialized || ctx == nullptr)
        return false;

    currentContext = ctx;
    if (ctx->rend.isRenderFramebuffer) {
        static bool seen=false;
        if (!seen) { seen=true; if (FILE* f=fopen("ux0:/data/gxm41_z08.txt","a")) { fprintf(f,"skipped isRenderFramebuffer\n"); fclose(f); } }
        return true;
    }

    { if (!ta_parse(ctx))
        return false; }

    if (ctx->rend.isRTT) {
        static bool seen=false;
        if (!seen) { seen=true; if (FILE* f=fopen("ux0:/data/gxm41_z08.txt","a")) { fprintf(f,"skipped isRTT\n"); fclose(f); } }
        return true;
    } // RTT needs a separate native render-target implementation

    if (!packet) {
        packet = static_cast<Gxm41Packet*>(std::malloc(sizeof(Gxm41Packet)));
        if (!packet) {
            std::FILE* f = std::fopen("ux0:/data/gxm41_z08_live.txt", "w");
            if (f) { std::fputs("ERROR: Gxm41Packet allocation failed\n", f); std::fclose(f); }
            return false;
        }
    }

    { gxm41Prepare(ctx->rend, *packet); }  // actual newly parsed PVR scene, every frame
    // PERF47: decode waits before pixel writes. startScene protects vertex reuse.
    { z08Prepare(*packet); }
    return true;
}

bool GXMRenderer::Render()
{
#if defined(GXM41_NATIVE_GPU)
    if (!initialized || !currentContext || !packet || !live100.ready) return false;
    if (currentContext->rend.isRTT || currentContext->rend.isRenderFramebuffer) return false;
    Graphics* g = Graphics::getInstance();
    { if (!g->startScene()) return false; }
    bool drawOk; { drawOk = live100Draw(*packet); }
    { g->endScene(); }           // GXM39 Graphics already queues display here
    return drawOk;
#else
    return false;
#endif
}

bool GXMRenderer::Present()
{
#if defined(GXM41_NATIVE_GPU)
    // endScene() has already performed the display queue swap.
    return initialized;
#else
    return false;
#endif
}

Renderer* rend_GXM()
{
    return new GXMRenderer();
}
