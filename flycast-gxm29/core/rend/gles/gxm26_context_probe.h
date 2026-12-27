#pragma once
// GXM26A: lecture seule des pointeurs sceGxm appartenant a vitaGL.
// AUCUN sceGxmDraw, AUCUNE creation de contexte ni allocation GPU.
// Ce diagnostic NE prouve PAS qu'une scene GPU est active ou empruntable.
#ifdef __vita__
#include <psp2/gxm.h>
#include <cstdio>

// Symboles globaux C exposes par le code gxm.c de vitaGL.
// Le script check_vitagl_symbols.sh confirme leur presence dans la librairie locale.
extern "C" {
extern SceGxmContext *gxm_context;
extern SceGxmShaderPatcher *gxm_shader_patcher;
}

static inline void gxm26ContextProbe()
{
    static unsigned long long frames = 0;
    ++frames;
    if (!(frames <= 8ull || frames == 16ull || frames == 32ull ||
          frames == 64ull || (frames % 120ull) == 0ull))
        return;

    static bool headerWritten = false;
    std::FILE* f = std::fopen("ux0:/data/gxm26a_context.txt",
                              headerWritten ? "a" : "w");
    if (!f) return;
    if (!headerWritten) {
        std::fprintf(f, "GXM26A CONTEXT_PROBE_V1; vitaGL remains renderer; NO native draw\n");
        std::fprintf(f, "FRAME CONTEXT_OK PATCHER_OK CONTEXT_PTR PATCHER_PTR\n");
    }
    int n = std::fprintf(f, "%llu %d %d %p %p\n", frames,
         gxm_context ? 1 : 0, gxm_shader_patcher ? 1 : 0,
         static_cast<void*>(gxm_context), static_cast<void*>(gxm_shader_patcher));
    int closeResult = std::fclose(f);
    if (n > 0 && closeResult == 0) headerWritten = true;
}
#else
static inline void gxm26ContextProbe() {}
#endif
