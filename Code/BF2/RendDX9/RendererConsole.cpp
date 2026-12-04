
// Native renderer console bindings for fog, presentation and editor capture/LOD settings.
// [INFERRED] companion source placement. Availability follows the owning renderer or
// post-processing singleton; only the bindings declared below are published.

#ifdef BF2_IMAGE_RENDDX9
#include "../../RendDX9Abi/PluginAbi.h"
#if BF2_PLUGIN_ABI_NATIVE
#include "../Core/ConsoleObjectMacro.h"
#include "../Core/ConsoleObjects.h"
#include "../../RendDX9Abi/PluginEntry.h"
#include "../Core/IBase.h"
#include "../Core/Types.h"
#include "../Math/Vec3.h"
#include "../Geom/Terrain.h"                      // the water bindings' terrain arms
#include "../../RendDX9Abi/Vc71String.h"
#include "RendDX9Base.h"

#include <string>

namespace dice {
namespace hfe {
namespace dx9rend {

extern IBase* g_PostProductionFrameWorkOwner;     // BF2Render.cpp - ds:0x1023F7C0
extern void*  g_rendererBase;                     // RendDX9Init.cpp - dword_1023B970
extern IBase* g_Renderer;                         // BF2Render.cpp - dword_1023D098

// BF2Render.cpp - Renderer::makeTopWorldScreen (0x1002C5F0) and the two forced-lod
// setters (0x1002D480 / 0x1002D4A0) with the renderer dwords their GET arms read (+0x7DC / +0x7E0).
void rendererMakeTopWorldScreen(unsigned int resolution, renddx9abi::HostString name,
                                Vec3 position, float orthoExtent);
void rendererSetSkinnedMeshLod(int lod);
void rendererSetBundledMeshLod(int lod);
int  rendererGetSkinnedMeshLod();
int  rendererGetBundledMeshLod();
// BF2Render.cpp - the three global lod-distance scales (Renderer +0x8B0 / +0x8B4 / +0x8B8).
float rendererGetLodDistanceScale(unsigned int byteOffset);
void  rendererSetLodDistanceScale(unsigned int byteOffset, float value);
// BF2Render.cpp - drawHud's arms (0x1005CCC0) over the renderer byte +0x6B1.
bool rendererGetDrawHud();
void rendererSetDrawHud(bool on);
// BF2Render.cpp - drawNametags' arms over the renderer byte +0x6A8.
bool rendererGetDrawNametags();
void rendererSetDrawNametags(bool on);

namespace {

// Stands in for the original's file-scope list (the static at 0x10241668).
const char kRendererConsoleTag[] = "dx9rend.renderer";


// Boolean presentation properties: zero arguments reads, one writes.
// Require an active renderer; changing vsync resets its device.

bool getVSync()                     { return rendererGetVSync(g_rendererBase); }
void setVSync(bool value)           { rendererSetVSync(g_rendererBase, value); }
bool getPresentAsync()              { return rendererGetPresentAsync(g_rendererBase); }
void setPresentAsync(bool value)    { rendererSetPresentAsync(g_rendererBase, value); }
bool getPresentSpinIfBusy()         { return rendererGetPresentSpinIfBusy(g_rendererBase); }
void setPresentSpinIfBusy(bool value) { rendererSetPresentSpinIfBusy(g_rendererBase, value); }

// fogColor - ctor 0x100586B0 (type "Vec3"). Read arm 0x100588D0 -> the stored,
// normalised colour times 255. Write arm 0x10058930 -> divided by 255 on the way in.
Vec3 getFogColor()
{
    Vec3 v;
    postProductionGetFogColor255(&v.x);
    return v;
}

void setFogColor(const Vec3& v)
{
    postProductionSetFogColor255(&v.x);
}

// waterFogColor - ctor 0x10058950 (type "Vec3"). Read arm 0x10058AF1 -> 0x1004F700, write arm
// 0x10058B3D -> 0x1004F690, which stores the one colour into both water-fog colour slots.
Vec3 getWaterFogColor()
{
    Vec3 v;
    postProductionGetWaterFogColor255(&v.x);
    return v;
}

void setWaterFogColor(const Vec3& v)
{
    postProductionSetWaterFogColor255(&v.x);
}

// The water bindings below were missing: level water.con files run renderer.waterScroll,
// waterAnimSpeed, waterColor, waterSpecularColor, waterSpecularPower and waterFogStartEndAndBase,
// and without them the water kept the Terrain defaults (white colour, anim speed 10 against the
// usual 100, and shadows that brighten the water instead of darkening it). Read from the 1.50
// repack's RendDX9.dll (its addresses below; the region sits 0x6F0 above the image the other
// bindings here cite, cf. waterFogColor's ctor). Each terrain arm tests the terrain singleton itself (dword_1024B930) and reads zeros
// without one, so the bindings are always active.

// waterFogStartEndAndBase - ctor 0x10059240 (type "Vec4"), executor 0x100593D0: read arm
// 0x1004FF20 (slot B, +0x6C), write arm 0x10050540 (both slots, then the terrain's +0x41C).
Vec4 getWaterFogStartEndAndBase()
{
    Vec4 v;
    postProductionGetWaterFogStartEndAndBase(&v.x);
    return v;
}

void setWaterFogStartEndAndBase(const Vec4& v)
{
    postProductionSetWaterFogStartEndAndBase(&v.x);
    if (geom::terrain())
        geom::terrain()->m_lightingDirty = 1;
}

// waterScroll - ctor 0x1005C2C0 (type "Vec2"), executor 0x1005C520: terrain slots +0x88 / +0x8C.
Vec2 getWaterScroll()
{
    Vec2 v = { 0.0f, 0.0f };
    if (geom::terrain())
        geom::terrain()->getWaterScroll(&v);
    return v;
}

void setWaterScroll(const Vec2& v)
{
    if (geom::terrain())
        geom::terrain()->setWaterScroll(v.x, v.y);
}

// waterAnimSpeed - ctor 0x1005C620 (type "float"), executor 0x1005C780: slots +0x90 / +0x94.
float getWaterAnimSpeed()
{
    return geom::terrain() ? geom::terrain()->getWaterAnimSpeed() : 0.0f;
}

void setWaterAnimSpeed(float v)
{
    if (geom::terrain())
        geom::terrain()->setWaterAnimSpeed(v);
}

// waterNormalMap - ctor 0x1005C800 (type "std::string"), executor 0x1005C8F0: slots +0x98 /
// +0x9C (the set reloads the water through setupWater).
std::string getWaterNormalMap()
{
    if (!geom::terrain())
        return std::string();
    const vc71::string name = geom::terrain()->getWaterNormalMap();
    return std::string(name.c_str(), name.size());
}

void setWaterNormalMap(const std::string& name)
{
    if (geom::terrain())
        geom::terrain()->setWaterNormalMap(vc71::string(name.c_str()));
}

// waterSpecularColor - ctor 0x1005CAC0 (type "Vec4"), executor 0x1005CCC0: slots +0xA0 / +0xA4.
Vec4 getWaterSpecularColor()
{
    Vec4 v = { 0.0f, 0.0f, 0.0f, 0.0f };
    if (geom::terrain())
        geom::terrain()->getWaterSpecularColor(&v);
    return v;
}

void setWaterSpecularColor(const Vec4& v)
{
    if (geom::terrain())
        geom::terrain()->setWaterSpecularColor(v.x, v.y, v.z, v.w);
}

// waterColor - ctor 0x1005CE00 (type "Vec3"), executor 0x1005CF80: the first three floats of the
// terrain's water record (+0x710; 0x100DBFE0 reads, 0x100DC000 writes) - setWaterRecordConstants
// turns them into WaterColor.
Vec3 getWaterColor()
{
    Vec3 v = { 0.0f, 0.0f, 0.0f };
    if (geom::terrain())
    {
        const float* const record = geom::terrain()->m_waterRecord;
        v.x = record[0]; v.y = record[1]; v.z = record[2];
    }
    return v;
}

void setWaterColor(const Vec3& v)
{
    if (geom::terrain())
    {
        float* const record = geom::terrain()->m_waterRecord;
        record[0] = v.x; record[1] = v.y; record[2] = v.z;
    }
}

// waterSpecularPower - ctor 0x1005D090 (type "float"), executor 0x1005D1E0: slots +0xA8 / +0xAC.
float getWaterSpecularPower()
{
    return geom::terrain() ? geom::terrain()->getWaterSpecularPower() : 0.0f;
}

void setWaterSpecularPower(float v)
{
    if (geom::terrain())
        geom::terrain()->setWaterSpecularPower(v);
}


// The global lod-distance scales, which content scripts set.
float getGlobalStaticMeshLodDistanceScale()        { return rendererGetLodDistanceScale(0x8B0); }
void  setGlobalStaticMeshLodDistanceScale(float v) { rendererSetLodDistanceScale(0x8B0, v); }
float getGlobalBundleMeshLodDistanceScale()        { return rendererGetLodDistanceScale(0x8B4); }
void  setGlobalBundleMeshLodDistanceScale(float v) { rendererSetLodDistanceScale(0x8B4, v); }
float getGlobalSkinnedMeshLodDistanceScale()        { return rendererGetLodDistanceScale(0x8B8); }
void  setGlobalSkinnedMeshLodDistanceScale(float v) { rendererSetLodDistanceScale(0x8B8, v); }


// Native capture adapter. The renderer's compatibility path captures at a fixed 2048 square.

void consoleMakeTopWorldScreen(U32 resolution, const std::string& name, const Vec3& position,
                               float orthoExtent)
{
    rendererMakeTopWorldScreen(resolution, renddx9abi::HostString(name), position, orthoExtent);
}

BF2_CONSOLE_OBJECT("renderer", 2, 0)

// in the shipped static-initialiser order, ahead of fogColor.
BF2_CONSOLE_PROPERTY_FN(vsync, bool, g_rendererBase != 0,
                        getVSync(), setVSync, kRendererConsoleTag)
BF2_CONSOLE_PROPERTY_FN(presentAsync, bool, g_rendererBase != 0,
                        getPresentAsync(), setPresentAsync, kRendererConsoleTag)
BF2_CONSOLE_PROPERTY_FN(presentSpinIfBusy, bool, g_rendererBase != 0,
                        getPresentSpinIfBusy(), setPresentSpinIfBusy, kRendererConsoleTag)

BF2_CONSOLE_METHOD_4_STATIC_ACTIVE(makeTopWorldScreen, consoleMakeTopWorldScreen, g_Renderer != 0,
                                   U32, std::string, Vec3, float, kRendererConsoleTag)

BF2_CONSOLE_PROPERTY_FN(fogColor, Vec3, g_PostProductionFrameWorkOwner != 0,
                        getFogColor(), setFogColor, kRendererConsoleTag)
BF2_CONSOLE_PROPERTY_FN(waterFogColor, Vec3, g_PostProductionFrameWorkOwner != 0,
                        getWaterFogColor(), setWaterFogColor, kRendererConsoleTag)
BF2_CONSOLE_PROPERTY_FN(waterFogStartEndAndBase, Vec4, g_PostProductionFrameWorkOwner != 0,
                        getWaterFogStartEndAndBase(), setWaterFogStartEndAndBase, kRendererConsoleTag)

BF2_CONSOLE_PROPERTY_FN(waterScroll, Vec2, true,
                        getWaterScroll(), setWaterScroll, kRendererConsoleTag)
BF2_CONSOLE_PROPERTY_FN(waterAnimSpeed, float, true,
                        getWaterAnimSpeed(), setWaterAnimSpeed, kRendererConsoleTag)
BF2_CONSOLE_PROPERTY_FN(waterNormalMap, std::string, true,
                        getWaterNormalMap(), setWaterNormalMap, kRendererConsoleTag)
BF2_CONSOLE_PROPERTY_FN(waterSpecularColor, Vec4, true,
                        getWaterSpecularColor(), setWaterSpecularColor, kRendererConsoleTag)
BF2_CONSOLE_PROPERTY_FN(waterColor, Vec3, true,
                        getWaterColor(), setWaterColor, kRendererConsoleTag)
BF2_CONSOLE_PROPERTY_FN(waterSpecularPower, float, true,
                        getWaterSpecularPower(), setWaterSpecularPower, kRendererConsoleTag)

BF2_CONSOLE_PROPERTY_FN(globalStaticMeshLodDistanceScale, float, g_Renderer != 0,
                        getGlobalStaticMeshLodDistanceScale(), setGlobalStaticMeshLodDistanceScale,
                        kRendererConsoleTag)
BF2_CONSOLE_PROPERTY_FN(globalBundleMeshLodDistanceScale, float, g_Renderer != 0,
                        getGlobalBundleMeshLodDistanceScale(), setGlobalBundleMeshLodDistanceScale,
                        kRendererConsoleTag)
BF2_CONSOLE_PROPERTY_FN(globalSkinnedMeshLodDistanceScale, float, g_Renderer != 0,
                        getGlobalSkinnedMeshLodDistanceScale(), setGlobalSkinnedMeshLodDistanceScale,
                        kRendererConsoleTag)

BF2_CONSOLE_PROPERTY_FN(forceSkinnedMeshLod, int, g_Renderer != 0,
                        rendererGetSkinnedMeshLod(), rendererSetSkinnedMeshLod, kRendererConsoleTag)
BF2_CONSOLE_PROPERTY_FN(forceBundledMeshLod, int, g_Renderer != 0,
                        rendererGetBundledMeshLod(), rendererSetBundledMeshLod, kRendererConsoleTag)

// drawHud - ctor 0x1005CB70 (type "bool"), active while g_Renderer exists (0x1005B930).
BF2_CONSOLE_PROPERTY_FN(drawHud, bool, g_Renderer != 0,
                        rendererGetDrawHud(), rendererSetDrawHud, kRendererConsoleTag)

// drawNametags - ctor 0x10055940 (type "bool", built like drawHud's), arms 0x10055A90 over the
// renderer byte +0x6A8 (1.50 repack RendDX9.dll). Its active test is taken to be drawHud's.
BF2_CONSOLE_PROPERTY_FN(drawNametags, bool, g_Renderer != 0,
                        rendererGetDrawNametags(), rendererSetDrawNametags, kRendererConsoleTag)

} // anonymous namespace

bool registerRendererConsoleObjects()
{
    return mainConsoleObjects->registerConsoleObjects(
        consoleBindingList(kRendererConsoleTag));
}

bool unregisterRendererConsoleObjects()
{
    return mainConsoleObjects->unregisterConsoleObjects(
        consoleBindingList(kRendererConsoleTag));
}

} // namespace dx9rend
} // namespace hfe
} // namespace dice

#endif // BF2_PLUGIN_ABI_NATIVE
#endif // BF2_IMAGE_RENDDX9
