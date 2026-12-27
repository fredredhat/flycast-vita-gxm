#pragma once

#include "hw/pvr/Renderer_if.h"
#include "gxm41_geometry.h"

// GXM41 : moteur graphique PowerVR natif pour PS Vita.
// Aucun appel OpenGL ni vitaGL dans cette interface.

class GXMRenderer final : public Renderer
{
public:
    GXMRenderer() = default;
    ~GXMRenderer() override = default;

    bool Init() override;
    void Resize(int width, int height) override;
    void Term() override;

    bool Process(TA_context* ctx) override;
    bool Render() override;
    bool Present() override;

private:
    TA_context* currentContext = nullptr;
    bool initialized = false;
    Gxm41Packet* packet = nullptr;  // allocated lazily after VM initialization
    unsigned long long decodedFrames = 0;
    unsigned long long changedFrames = 0;
    unsigned int lastFrameHash = 0;
    bool haveFrameHash = false;
};

Renderer* rend_GXM();
