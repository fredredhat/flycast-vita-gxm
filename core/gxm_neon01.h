// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#if !defined(__ARM_NEON) && !defined(__ARM_NEON__)
#error "NEON01 requires ARM NEON"
#endif
#if __BYTE_ORDER__ != __ORDER_LITTLE_ENDIAN__
#error "NEON01 requires little endian"
#endif
#include <arm_neon.h>
namespace gxm_neon01 {
inline uint8x8_t expand5(uint16x8_t x) {
    uint8x8_t t = vshl_n_u8(vmovn_u16(x),3);
    return vorr_u8(t,vshr_n_u8(t,5));
}
inline uint8x8_t expand4(uint16x8_t x) {
    uint8x8_t t = vshl_n_u8(vmovn_u16(x),4);
    return vorr_u8(t,vshr_n_u8(t,4));
}
// Modes match PAL_RAM_CTRL. Palette entries occupy the low 16 bits of u32.
template<int Mode, bool Palette>
inline void convert(const unsigned char* in, unsigned char* out, unsigned count,
                    unsigned ts, unsigned ref) {
    const unsigned layer=ts>>30;
    for (unsigned i=0;i<count;i+=8) {
        uint8x8x4_t c;
        if (Mode==3) {
            c=vld4_u8(in);
            uint8x8_t t=c.val[0]; c.val[0]=c.val[2]; c.val[2]=t;
        } else {
            uint16x8_t w;
            if (Palette) {
                const auto lo=vreinterpretq_u32_u8(vld1q_u8(in));
                const auto hi=vreinterpretq_u32_u8(vld1q_u8(in+16));
                w=vcombine_u16(vmovn_u32(lo),vmovn_u32(hi));
            } else w=vreinterpretq_u16_u8(vld1q_u8(in));
            if (Mode==2) {
                c.val[0]=expand4(vshrq_n_u16(w,8));
                c.val[1]=expand4(vshrq_n_u16(w,4));
                c.val[2]=expand4(w);
                c.val[3]=expand4(vshrq_n_u16(w,12));
            } else {
                c.val[0]=expand5(Mode==1?vshrq_n_u16(w,11):vshrq_n_u16(w,10));
                const auto g=vshrq_n_u16(w,5);
                const auto g6=vshl_n_u8(vmovn_u16(g),2);
                c.val[1]=Mode==1?vorr_u8(g6,vshr_n_u8(g6,6)):expand5(g);
                c.val[2]=expand5(w);
                c.val[3]=Mode==1?vdup_n_u8(255):vmovn_u16(vcgeq_u16(w,vdupq_n_u16(32768)));
            }
        }
        if (!layer || (ts&(1u<<19))) c.val[3]=vdup_n_u8(255);
        else if (layer==1) c.val[3]=vcge_u8(c.val[3],vdup_n_u8(ref));
        vst4_u8(out,c);
        in+=Palette?32:16;
        out+=32;
    }
}
template<bool Palette>
inline void pixels(unsigned mode,const void* src,void* dst,unsigned count,unsigned ts,unsigned ref) {
    auto in=static_cast<const unsigned char*>(src);
    auto out=static_cast<unsigned char*>(dst);
    switch(mode) {
    case 0: convert<0,Palette>(in,out,count,ts,ref); break;
    case 1: convert<1,Palette>(in,out,count,ts,ref); break;
    case 2: convert<2,Palette>(in,out,count,ts,ref); break;
    case 3: if (Palette) convert<3,true>(in,out,count,ts,ref); break;
    }
}
inline void storeQueue(void* dst,const void* src) {
    auto a=static_cast<const unsigned char*>(src);
    auto b=static_cast<unsigned char*>(dst);
    auto l=vld1q_u8(a), h=vld1q_u8(a+16);
    vst1q_u8(b,l); vst1q_u8(b+16,h);
}
template<class T> inline void clear(T& buf) {
    static_assert(sizeof(buf)%16==0,"audio buffer length");
    auto b=reinterpret_cast<unsigned char*>(&buf);
    for (unsigned i=0;i<sizeof(buf);i+=16) vst1q_u8(b+i,vdupq_n_u8(0));
}
template<class V,class T> inline void vertices(const V* src,T* out,unsigned count) {
    static_assert(sizeof(T)==20 && __builtin_offsetof(T,v)==16 &&
                  __builtin_offsetof(V,v)==16 && __builtin_offsetof(V,u)==12 &&
                  __builtin_offsetof(T,u)==12,"unexpected XYZUV");
    for(unsigned i=0;i<count;++i) {
        auto a=reinterpret_cast<const unsigned char*>(&src[i]);
        auto b=reinterpret_cast<unsigned char*>(&out[i]);
        vst1q_u8(b,vld1q_u8(a));
        out[i].v=src[i].v;
    }
}
}
