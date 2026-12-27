#include <cstdio>
#include "Triangle.h"

#include "commonUtils.h"
#include "Logger.h"

#include <math.h>
#include <assert.h>

#define PI 3.14159265358979323846

//#define GXM_CONTEXT Graphics::getInstance()->getGxmContext()

/*
The build process for the sample embeds the shader programs directly into the
executable using the symbols below.  This is purely for convenience, it is
equivalent to simply load the binary file into memory and cast the contents
to type SceGxmProgram.
*/
extern const SceGxmProgram clear_v_gxp_start;
extern const SceGxmProgram clear_f_gxp_start;
extern const SceGxmProgram color_v_gxp_start;
extern const SceGxmProgram color_f_gxp_start;
extern const SceGxmProgram texture_v_gxp_start;
extern const SceGxmProgram texture_f_gxp_start;

static const SceGxmProgram *const clearVertexProgramGXP = &clear_v_gxp_start;
static const SceGxmProgram *const clearFragmentProgramGXP = &clear_f_gxp_start;
static const SceGxmProgram *const basicVertexProgramGXP = &color_v_gxp_start;
static const SceGxmProgram *const basicFragmentProgramGXP = &color_f_gxp_start;

//----------------------------------------------------------------------------------
// Triangle class
//----------------------------------------------------------------------------------

Triangle::Triangle() :
	clearVertices((ClearVertex*)Graphics::getInstance()->allocGraphicsMem(
		SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE,
		3 * sizeof(ClearVertex),
		4,
		SCE_GXM_MEMORY_ATTRIB_READ,
		&clearVerticesUID
	)),
	clearIndices((uint16_t*)Graphics::getInstance()->allocGraphicsMem(
		SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE,
		3 * sizeof(uint16_t),
		2,
		SCE_GXM_MEMORY_ATTRIB_READ,
		&clearIndicesUID
	)),
	basicVertices((BasicVertex*)Graphics::getInstance()->allocGraphicsMem(
		SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE,
		9 * sizeof(BasicVertex),
		4,
		SCE_GXM_MEMORY_ATTRIB_READ,
		&basicVerticesUID
	)),
	basicIndices((uint16_t*)Graphics::getInstance()->allocGraphicsMem(
		SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE,
		9 * sizeof(uint16_t),
		2,
		SCE_GXM_MEMORY_ATTRIB_READ,
		&basicIndicesUID
	))
{
	clearVertexProgram_ptr = nullptr;
	basicVertexProgram_ptr = nullptr;
	clearFragmentProgram_ptr = nullptr;
	basicFragmentProgram_ptr = nullptr;

	clearVertexProgramID = nullptr;
	clearFragmentProgramID = nullptr;
	basicVertexProgramID = nullptr;
	basicFragmentProgramID = nullptr;

	clearVerticesUID = -1;
	clearIndicesUID = -1;
	basicVerticesUID = -1;
	basicIndicesUID = -1;

	triangleRotation = 0.0f;
    textureVertices = nullptr;
    textureIndices = nullptr;
    texturePixels = nullptr;
    textureVerticesUID = -1;
    textureIndicesUID = -1;
    texturePixelsUID = -1;
    textureVertexProgram_ptr = nullptr;
    textureFragmentProgram_ptr = nullptr;
    textureWvpParam = nullptr;
}

Triangle::~Triangle()
{
}

void Triangle::init()
{
	vitaPrintf("\nInitializing a triangle object\n");
	int error = 0;

	//register the programs with the patcher that were compiled and linked to using the CG tool
	clearVertexProgramID = Graphics::getInstance()->patcherRegisterProgram(clearVertexProgramGXP);
	clearFragmentProgramID = Graphics::getInstance()->patcherRegisterProgram(clearFragmentProgramGXP);
	basicVertexProgramID = Graphics::getInstance()->patcherRegisterProgram(basicVertexProgramGXP);
	basicFragmentProgramID = Graphics::getInstance()->patcherRegisterProgram(basicFragmentProgramGXP);
    textureVertexProgramID = Graphics::getInstance()->patcherRegisterProgram(&texture_v_gxp_start);
    textureFragmentProgramID = Graphics::getInstance()->patcherRegisterProgram(&texture_f_gxp_start);

	//create vertex format for clear triangle
	SceGxmVertexAttribute clearVertexAttribs[1];
	clearVertexAttribs[0].streamIndex = 0;
	clearVertexAttribs[0].offset = 0;
	clearVertexAttribs[0].format = SCE_GXM_ATTRIBUTE_FORMAT_F32;
	clearVertexAttribs[0].componentCount = 2;
	//This is set in Graphics::patcherCreateVertexProgram()
	//clearVertexAttribs[0].regIndex = sceGxmProgramParameterGetResourceIndex(paramClearPositionAttribute_ptr);

	//create vertex format for a shaded triangle
	SceGxmVertexAttribute basicVertexAttribs[2];
	basicVertexAttribs[0].streamIndex = 0;
	basicVertexAttribs[0].offset = 0;
	basicVertexAttribs[0].format = SCE_GXM_ATTRIBUTE_FORMAT_F32;
	basicVertexAttribs[0].componentCount = 3;
	//This is set in Graphics::patcherCreateVertexProgram()
	//basicVertexAttribs[0].regIndex = sceGxmProgramParameterGetResourceIndex(paramBasicPositionAttribute_ptr);

	basicVertexAttribs[1].streamIndex = 0;
	basicVertexAttribs[1].offset = 12; //(x, y, z) * 4
	basicVertexAttribs[1].format = SCE_GXM_ATTRIBUTE_FORMAT_U8N;
	basicVertexAttribs[1].componentCount = 4;
	//This is set in Graphics::patcherCreateVertexProgram()
	//basicVertexAttribs[1].regIndex = sceGxmProgramParameterGetResourceIndex(paramBasicColorAttribute_ptr);
	
	//Set up the graphics system to create the correct kind of shader for intended geometry
	Graphics::getInstance()->patcherSetProgramCreationParams(GXM_CLEAR_INDEX_16BIT);
	//TO DO: Graphics::getInstance()->patcherSetProgramCreationParams(outputRegister = SCE_GXM_OUTPUT_REGISTER_FORMAT_UCHAR4);
	//TO DO: Graphics::getInstance()->patcherSetProgramCreationParams(Vertex Stream Params/Count);
	//Create the clear programs
	clearVertexProgram_ptr = Graphics::getInstance()->patcherCreateVertexProgram(
		clearVertexProgramID, 
		clearVertexAttribs, 
		1, 
		"aPosition"
	);
	clearFragmentProgram_ptr = Graphics::getInstance()->patcherCreateFragmentProgram(
		clearFragmentProgramID,
		clearVertexProgramID
	);

	//Set up the graphics system to create the correct kind of shader for intended geometry
	Graphics::getInstance()->patcherSetProgramCreationParams(GXM_BASIC_INDEX_16BIT);
	//Create the color programs
	basicVertexProgram_ptr = Graphics::getInstance()->patcherCreateVertexProgram(
		basicVertexProgramID,
		basicVertexAttribs,
		2,
		"aPosition", "aColor"
	);
	basicFragmentProgram_ptr = Graphics::getInstance()->patcherCreateFragmentProgram(
		basicFragmentProgramID, 
		basicVertexProgramID
	);

	// Create the native sceGxm texture programs (x,y,z,u,v).
    SceGxmVertexAttribute textureAttrs[2] = {};
    textureAttrs[0].streamIndex = 0;
    textureAttrs[0].offset = 0;
    textureAttrs[0].format = SCE_GXM_ATTRIBUTE_FORMAT_F32;
    textureAttrs[0].componentCount = 3;
    textureAttrs[1].streamIndex = 0;
    textureAttrs[1].offset = 12;
    textureAttrs[1].format = SCE_GXM_ATTRIBUTE_FORMAT_F32;
    textureAttrs[1].componentCount = 2;

    Graphics::getInstance()->patcherSetProgramCreationParams(GXM_TEXTURE_INDEX_16BIT);
    textureVertexProgram_ptr = Graphics::getInstance()->patcherCreateVertexProgram(
        textureVertexProgramID, textureAttrs, 2, "aPosition", "aTexcoord");
    textureFragmentProgram_ptr = Graphics::getInstance()->patcherCreateFragmentProgram(
        textureFragmentProgramID, textureVertexProgramID);
    textureWvpParam = sceGxmProgramFindParameterByName(&texture_v_gxp_start, "wvp");
    assert(textureVertexProgram_ptr && textureFragmentProgram_ptr && textureWvpParam);

    //The memory for all of these was allocated before the constructor 
	vitaPrintf("Setting up clear vertices\n");
	//create clear triangle vertices/indice
	clearVertices[0].x = -1.0f;
	clearVertices[0].y = -1.0f;
	clearVertices[1].x = 3.0f;
	clearVertices[1].y = -1.0f;
	clearVertices[2].x = -1.0f;
	clearVertices[2].y = 3.0f;

	vitaPrintf("Setting up clear indices\n");
	clearIndices[0] = 0;
	clearIndices[1] = 1;
	clearIndices[2] = 2;


    vitaPrintf("Setting up 3 batched triangles\\n");

    const float centres[3] = {-0.75f, 0.0f, 0.75f};
    const float x[3] = {0.0f, 0.28f, -0.28f};
    const float y[3] = {0.40f, -0.36f, -0.36f};

    const unsigned int couleurs[3] = {
        static_cast<unsigned int>(COLOR_RED),
        static_cast<unsigned int>(COLOR_GREEN),
        static_cast<unsigned int>(COLOR_BLUE)
    };

    for (int t = 0; t < 3; ++t) {
        for (int v = 0; v < 3; ++v) {
            const int i = t * 3 + v;

            basicVertices[i].x = centres[t] + x[v];
            basicVertices[i].y = y[v];
            basicVertices[i].z = 0.0f;
            basicVertices[i].color = couleurs[(t + v) % 3];

            basicIndices[i] = (uint16_t)i;
        }
    }

	// GPU-visible buffers for 4 vertices, 6 indices, and a 64x64 checkerboard.
    textureVertices = (TextureVertex*)Graphics::getInstance()->allocGraphicsMem(
        SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE,
        4 * sizeof(TextureVertex), 4, SCE_GXM_MEMORY_ATTRIB_READ, &textureVerticesUID);
    textureIndices = (uint16_t*)Graphics::getInstance()->allocGraphicsMem(
        SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE,
        6 * sizeof(uint16_t), 2, SCE_GXM_MEMORY_ATTRIB_READ, &textureIndicesUID);
    texturePixels = Graphics::getInstance()->allocGraphicsMem(
        SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE,
        256 * 256 * sizeof(uint32_t), 4, SCE_GXM_MEMORY_ATTRIB_READ, &texturePixelsUID);
    assert(textureVertices && textureIndices && texturePixels);

    const TextureVertex quad[4] = {
        {-0.65f, -0.65f, 0.0f, 0.0f, 1.0f},
        { 0.65f, -0.65f, 0.0f, 1.0f, 1.0f},
        {-0.65f,  0.65f, 0.0f, 0.0f, 0.0f},
        { 0.65f,  0.65f, 0.0f, 1.0f, 0.0f}
    };
    const uint16_t quadIndices[6] = {0, 1, 2, 2, 1, 3};
    for (int i = 0; i < 4; ++i) textureVertices[i] = quad[i];
    for (int i = 0; i < 6; ++i) textureIndices[i] = quadIndices[i];
    // GXM39TEX_CODEVERONICA : charge une texture PVR deja decodee.
    // En cas de lecture impossible, dessin du damier de secours.
    uint32_t* pixel = static_cast<uint32_t*>(texturePixels);
    std::FILE* texFile = std::fopen("app0:/gxm15_tex_080BE180.rgba", "rb");
    bool loaded = false;
    if (texFile) {
        const size_t n = std::fread(texturePixels, 1, 256 * 256 * 4, texFile);
        const int extra = std::fgetc(texFile);
        std::fclose(texFile);
        loaded = (n == 256 * 256 * 4 && extra == EOF);
    }
    if (!loaded) {
        vitaPrintf("GXM39 TEX: fichier absent/invalide, damier de secours\n");
        for (unsigned int y = 0; y < 256; ++y) {
            for (unsigned int x = 0; x < 256; ++x) {
                const bool bright = (((x / 16) + (y / 16)) & 1u) == 0;
                pixel[y * 256 + x] = bright ? 0xFFFFFFFFu : 0xFF303030u;
            }
        }
    } else {
        vitaPrintf("GXM39 TEX: texture Code Veronica chargee (256x256)\n");
    }

    int textureRC = sceGxmTextureInitLinear(&checkerTexture, texturePixels,
        SCE_GXM_TEXTURE_FORMAT_U8U8U8U8_ABGR, 256, 256, 0);
    assert(textureRC == 0);
    sceGxmTextureSetMinFilter(&checkerTexture, SCE_GXM_TEXTURE_FILTER_POINT);
    sceGxmTextureSetMagFilter(&checkerTexture, SCE_GXM_TEXTURE_FILTER_POINT);

    vitaPrintf("Loading World-View-Projection parameters from vertex program at address: %p\n", sceGxmShaderPatcherGetProgramFromId(basicVertexProgramID));
	const SceGxmProgramParameter* wvpParam_ptr = sceGxmProgramFindParameterByName(sceGxmShaderPatcherGetProgramFromId(basicVertexProgramID), "wvp");
	assert(wvpParam_ptr && (sceGxmProgramParameterGetCategory(wvpParam_ptr) == SCE_GXM_PARAMETER_CATEGORY_UNIFORM));
	_wvpParams.insert(_wvpParams.begin(), std::make_pair("wvp", wvpParam_ptr));
}

void Triangle::update()
{
	//update trianlge angle
	triangleRotation = 0.0f; // GXM39: test proportions
	if (triangleRotation > ((float)PI * 2.f))
		triangleRotation -= ((float)PI * 2.f);

	//4x4 matrix for rotation
	float aspectRatio = (float)DISPLAY_WIDTH / (float)DISPLAY_HEIGHT;

	float s = sin(triangleRotation);
	float c = cos(triangleRotation);

	//update the World View Projection data
	wvpData[0] = c / aspectRatio;
	wvpData[1] = s;
	wvpData[2] = 0.0f;
	wvpData[3] = 0.0f;

	wvpData[4] = -s / aspectRatio;
	wvpData[5] = c;
	wvpData[6] = 0.0f;
	wvpData[7] = 0.0f;

	wvpData[8] = 0.0f;
	wvpData[9] = 0.0f;
	wvpData[10] = 1.0f;
	wvpData[11] = 0.0f;

	wvpData[12] = 0.0f;
	wvpData[13] = 0.0f;
	wvpData[14] = 0.0f;
	wvpData[15] = 1.0f;
}

void Triangle::cleanup()
{	
	vitaPrintf("\nCleaning up after a triangle object\n");

	/* This is done automatically in Graphics::shutdown()
	Graphics::getInstance()->patcherUnregisterProgram(basicFragmentProgramID);
	Graphics::getInstance()->patcherUnregisterProgram(basicVertexProgramID);
	Graphics::getInstance()->patcherUnregisterProgram(clearFragmentProgramID);
	Graphics::getInstance()->patcherUnregisterProgram(clearVertexProgramID);
	*/
}

void Triangle::draw()
{
	//set clear shaders
	Graphics::getInstance()->patcherSetVertexProgram(clearVertexProgram_ptr);
	Graphics::getInstance()->patcherSetFragmentProgram(clearFragmentProgram_ptr);
	//draw the clear triangle
	Graphics::getInstance()->patcherSetVertexStream(0, clearVertices);
	Graphics::getInstance()->draw(SCE_GXM_PRIMITIVE_TRIANGLES, SCE_GXM_INDEX_FORMAT_U16, clearIndices, 3);

	// Render one textured quad with 4 vertices and 6 indices.
    Graphics::getInstance()->patcherSetVertexProgram(textureVertexProgram_ptr);
    Graphics::getInstance()->patcherSetFragmentProgram(textureFragmentProgram_ptr);
    void* uniforms = nullptr;
    Graphics::getInstance()->patcherSetVertexProgramConstants(
        uniforms, textureWvpParam, 0, 16, wvpData);
    Graphics::getInstance()->setFragmentTexture(&checkerTexture);
    Graphics::getInstance()->patcherSetVertexStream(0, textureVertices);
    Graphics::getInstance()->draw(SCE_GXM_PRIMITIVE_TRIANGLES,
        SCE_GXM_INDEX_FORMAT_U16, textureIndices, 6);

}