// [CHOSEN, not recovered] OpenBF2's demo viewer: draws its overlay over the finished world - the
// players through walls and the followed player's line of sight - from the frame the viewer
// publishes (Game/DemoRecorder/DemoViewerOverlay.h). Outside demo playback there is no frame and
// nothing here runs.
//
// The players through walls: each soldier the viewer lists is noted while the world draws him
// (SkinnedMesh::draw), then drawn again here in his team's colour where something hides him. With a
// stencil buffer, a first pass marks the pixels where the soldiers are seen and a second colours the
// rest of each soldier once per pixel, so a soldier never tints himself; without one, the colour
// goes wherever the depth test fails, his own far side included.
//
// Everything goes through the renderer's state manager, and what it changes is put back: the
// render states by its bracket, the shaders and the shader constants from its mirror.

#ifdef BF2_IMAGE_RENDDX9

#include "../../RendDX9Abi/HfeAbi.h"
#include "../../RendDX9Abi/PluginAbi.h"
#include "../../RendDX9Abi/PluginEntry.h"
#include "../../RendDX9Abi/Frontier.h"
#include "RendDX9Base.h"
#include "../RendMisc/IRenderView.h"
#include "../Geom/SkinnedMesh.h"
#include "../Game/DemoRecorder/DemoViewerOverlay.h"
#include "../Math/Mat4.h"

#include <windows.h>
#include <d3d9.h>

#include <cmath>
#include <cstring>

namespace dice {
namespace hfe {
namespace dx9rend {

extern void* g_rendererBase;
void rendererDrawPrimitive(unsigned int primCount, unsigned int type, unsigned int startVertex);
void rendererDrawIndexedPrimitive(unsigned int primCount, unsigned int type, int baseVertex,
                                  unsigned int minIndex, unsigned int numVertices,
                                  unsigned int startIndex);

namespace {

// The vertex constants: c0..c3 the object-to-clip matrix's columns, then three per bone (the first
// three columns of its matrix) for up to 26 bones, as the game's skinned shaders take them. The
// pixel shader's one constant is the colour.
const unsigned int objectToClipRegister = 0;
const unsigned int bonesRegister = 4;
const unsigned int maxBones = 26;
const unsigned int usedVertexRegisters = bonesRegister + 3 * maxBones;

// The line of sight's half width and the end mark's half size, per metre from the camera: about
// two pixels wide and a six-pixel square at 800 x 600, whatever the distance.
const float lineHalfWidthPerMetre = 0.0012f;
const float endHalfSizePerMetre = 0.004f;

// The skinning is the game's two-bone blend (SkinnedMesh.fx's skinSoldier*): the first index with
// the vertex's weight, the second with the rest. The Log variants write the logarithmic depth a
// mod's shaders may use (DemoOverlayFrame::logDepthFar), per pixel as those shaders do: c1.x is
// 1 / log2(far + 1), c1.y how far the depth is pulled toward the camera.
const char shaderSource[] =
    "float4 objectToClip[4] : register(c0);\n"
    "float4 bones[78] : register(c4);\n"
    "float4 colour : register(c0);\n"
    "float4 depthParams : register(c1);\n"
    "float4 toClip(float3 p)\n"
    "{\n"
    "    float4 q = float4(p, 1.0);\n"
    "    return float4(dot(q, objectToClip[0]), dot(q, objectToClip[1]),\n"
    "                  dot(q, objectToClip[2]), dot(q, objectToClip[3]));\n"
    "}\n"
    "float3 skin(float4 p, int bone)\n"
    "{\n"
    "    return float3(dot(p, bones[bone]), dot(p, bones[bone + 1]), dot(p, bones[bone + 2]));\n"
    "}\n"
    "float4 skinnedClip(float4 position, float weight, float4 indices)\n"
    "{\n"
    "    int4 index = D3DCOLORtoUBYTE4(indices);\n"
    "    float4 p = float4(position.xyz, 1.0);\n"
    "    return toClip(skin(p, index.x * 3) * weight + skin(p, index.y * 3) * (1.0 - weight));\n"
    "}\n"
    "float4 skinnedVS(float4 position : POSITION, float weight : BLENDWEIGHT,\n"
    "                 float4 indices : BLENDINDICES) : POSITION\n"
    "{\n"
    "    return skinnedClip(position, weight, indices);\n"
    "}\n"
    "float4 lineVS(float4 position : POSITION) : POSITION\n"
    "{\n"
    "    return toClip(position.xyz);\n"
    "}\n"
    "float4 colourPS() : COLOR\n"
    "{\n"
    "    return colour;\n"
    "}\n"
    "struct LogVertex\n"
    "{\n"
    "    float4 position : POSITION;\n"
    "    float w1 : TEXCOORD0;\n"
    "};\n"
    "LogVertex skinnedLogVS(float4 position : POSITION, float weight : BLENDWEIGHT,\n"
    "                       float4 indices : BLENDINDICES)\n"
    "{\n"
    "    LogVertex v;\n"
    "    v.position = skinnedClip(position, weight, indices);\n"
    "    v.w1 = v.position.w + 1.0;\n"
    "    return v;\n"
    "}\n"
    "LogVertex lineLogVS(float4 position : POSITION)\n"
    "{\n"
    "    LogVertex v;\n"
    "    v.position = toClip(position.xyz);\n"
    "    v.w1 = v.position.w + 1.0;\n"
    "    return v;\n"
    "}\n"
    "struct LogPixel\n"
    "{\n"
    "    float4 colour : COLOR;\n"
    "    float depth : DEPTH;\n"
    "};\n"
    "LogPixel colourLogPS(float w1 : TEXCOORD0)\n"
    "{\n"
    "    LogPixel p;\n"
    "    p.colour = colour;\n"
    "    p.depth = saturate(log2(w1) * depthParams.x) - depthParams.y;\n"
    "    return p;\n"
    "}\n";

// d3dx9_25's D3DXCompileShader and the ID3DXBuffer it answers with.
struct D3dxBuffer : IUnknown
{
    virtual void* __stdcall GetBufferPointer() = 0;
    virtual DWORD __stdcall GetBufferSize() = 0;
};
typedef HRESULT (__stdcall* CompileShaderFn)(const char* source, UINT length, const void* defines,
                                             void* include, const char* function, const char* profile,
                                             DWORD flags, D3dxBuffer** shader, D3dxBuffer** errors,
                                             void** constants);

// The line and its end mark: two quads.
const unsigned int lineVertices = 12;

struct Resources
{
    IDirect3DDevice9* device;
    bool ready;
    IDirect3DVertexShader9* skinnedVS;
    IDirect3DVertexShader9* lineVS;
    IDirect3DPixelShader9* colourPS;
    IDirect3DVertexShader9* skinnedLogVS;
    IDirect3DVertexShader9* lineLogVS;
    IDirect3DPixelShader9* colourLogPS;
    IDirect3DVertexDeclaration9* lineDeclaration;
    IDirect3DVertexBuffer9* lineBuffer;
};
Resources s_resources = { 0, false, 0, 0, 0, 0, 0, 0, 0, 0 };

// This frame's overlay, asked once per frame, and the soldiers' meshes noted while it drew.
const DemoOverlayFrame* s_frame = 0;
unsigned int s_frameOrdinal = 0xFFFFFFFFu;
// The view the world is drawn with, taken when the frame is first asked for - while the world's
// meshes are being sent (SkinnedMesh::draw) - in case the render view changes before the overlay.
bool s_worldViewTaken = false;
Mat4 s_worldViewProjection;
Mat4 s_worldCamera;
struct NotedMesh
{
    geom::SkinnedMesh* mesh;
    int soldier;            // index into the frame's soldiers
};
const int maxNotedMeshes = 512;
NotedMesh s_noted[maxNotedMeshes];
int s_notedCount = 0;

IDirect3DDevice9* device()
{
    return g_rendererBase
        ? *reinterpret_cast<IDirect3DDevice9**>(static_cast<unsigned char*>(g_rendererBase) + 0x0C) : 0;
}

const DemoOverlayFrame* currentFrame()
{
    const unsigned int ordinal = rendererFrameOrdinal();
    if (ordinal != s_frameOrdinal)
    {
        s_frameOrdinal = ordinal;
        s_notedCount = 0;
        s_worldViewTaken = false;
        if (IRenderView* const view = rendererGetRenderViewDup())
        {
            s_worldViewProjection = *view->getViewProjectionMatrixPtr();
            s_worldCamera = *view->getViewMatrixPtr();
            s_worldViewTaken = true;
        }
        void* const overlay = classManager
            ? classManager->getSimpleSingleton(renddx9abi::HostString(BF2_DEMO_VIEWER_OVERLAY_SINGLETON))
            : 0;
        s_frame = overlay ? static_cast<IDemoViewerOverlay*>(overlay)->getDemoOverlayFrame() : 0;
    }
    return s_frame;
}

D3dxBuffer* compile(CompileShaderFn compileShader, const char* function, const char* profile)
{
    D3dxBuffer* code = 0;
    D3dxBuffer* errors = 0;
    const HRESULT hr = compileShader(shaderSource, sizeof(shaderSource) - 1, 0, 0, function, profile, 0,
                                     &code, &errors, 0);
    if (errors)
    {
        ::renddx9abi::logf("demo viewer overlay: %s: %s", function,
                           static_cast<const char*>(errors->GetBufferPointer()));
        errors->Release();
    }
    if (FAILED(hr) && code)
    {
        code->Release();
        code = 0;
    }
    return code;
}

// The shaders, the line's vertex declaration and buffer, made once per device. A device the
// renderer replaced leaves its objects behind.
bool ensureResources()
{
    IDirect3DDevice9* const dev = device();
    if (!dev)
        return false;
    if (s_resources.device == dev)
        return s_resources.ready;
    Resources fresh = { dev, false, 0, 0, 0, 0, 0, 0, 0, 0 };
    s_resources = fresh;

    HMODULE d3dx = ::GetModuleHandleA("d3dx9_25.dll");
    if (!d3dx)
        d3dx = ::LoadLibraryA("d3dx9_25.dll");
    const CompileShaderFn compileShader =
        d3dx ? reinterpret_cast<CompileShaderFn>(::GetProcAddress(d3dx, "D3DXCompileShader")) : 0;
    if (!compileShader)
    {
        ::renddx9abi::logf("demo viewer overlay: no D3DXCompileShader");
        return false;
    }
    D3dxBuffer* const skinned = compile(compileShader, "skinnedVS", "vs_2_0");
    D3dxBuffer* const line = compile(compileShader, "lineVS", "vs_2_0");
    D3dxBuffer* const colour = compile(compileShader, "colourPS", "ps_2_0");
    D3dxBuffer* const skinnedLog = compile(compileShader, "skinnedLogVS", "vs_2_0");
    D3dxBuffer* const lineLog = compile(compileShader, "lineLogVS", "vs_2_0");
    D3dxBuffer* const colourLog = compile(compileShader, "colourLogPS", "ps_2_0");
    bool ok = skinned && line && colour && skinnedLog && lineLog && colourLog;
    if (ok)
        ok = SUCCEEDED(dev->CreateVertexShader(static_cast<const DWORD*>(skinned->GetBufferPointer()),
                                               &s_resources.skinnedVS))
          && SUCCEEDED(dev->CreateVertexShader(static_cast<const DWORD*>(line->GetBufferPointer()),
                                               &s_resources.lineVS))
          && SUCCEEDED(dev->CreatePixelShader(static_cast<const DWORD*>(colour->GetBufferPointer()),
                                              &s_resources.colourPS))
          && SUCCEEDED(dev->CreateVertexShader(static_cast<const DWORD*>(skinnedLog->GetBufferPointer()),
                                               &s_resources.skinnedLogVS))
          && SUCCEEDED(dev->CreateVertexShader(static_cast<const DWORD*>(lineLog->GetBufferPointer()),
                                               &s_resources.lineLogVS))
          && SUCCEEDED(dev->CreatePixelShader(static_cast<const DWORD*>(colourLog->GetBufferPointer()),
                                              &s_resources.colourLogPS));
    D3dxBuffer* const buffers[6] = { skinned, line, colour, skinnedLog, lineLog, colourLog };
    for (int i = 0; i < 6; ++i)
        if (buffers[i])
            buffers[i]->Release();

    const D3DVERTEXELEMENT9 elements[] = {
        { 0, 0, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0 },
        D3DDECL_END()
    };
    if (ok)
        ok = SUCCEEDED(dev->CreateVertexDeclaration(elements, &s_resources.lineDeclaration))
          && SUCCEEDED(dev->CreateVertexBuffer(lineVertices * 3 * sizeof(float), D3DUSAGE_WRITEONLY, 0,
                                               D3DPOOL_MANAGED, &s_resources.lineBuffer, 0));
    if (!ok)
        ::renddx9abi::logf("demo viewer overlay: could not make its shaders or buffers");
    s_resources.ready = ok;
    return ok;
}

DWORD floatBits(float value)
{
    DWORD bits;
    std::memcpy(&bits, &value, sizeof(bits));
    return bits;
}

// The depth buffer the world drew into has a stencil.
bool depthHasStencil()
{
    flushRenderTargetsSeam();
    IDirect3DSurface9* surface = 0;
    if (FAILED(device()->GetDepthStencilSurface(&surface)) || !surface)
        return false;
    D3DSURFACE_DESC desc;
    const bool known = SUCCEEDED(surface->GetDesc(&desc));
    surface->Release();
    return known && (desc.Format == D3DFMT_D24S8 || desc.Format == D3DFMT_D24FS8
                     || desc.Format == D3DFMT_D24X4S4 || desc.Format == D3DFMT_D15S1);
}

void setColour(const float colour[4])
{
    stateManagerSetPixelShaderConstantF(0, colour, 1);
}

// The world's depth is logarithmic (DemoOverlayFrame::logDepthFar).
bool logDepth()
{
    return s_frame && s_frame->logDepthFar > 0.0f;
}

// The shaders for the world's depth, and the log depth's constants: pull is how far toward the
// camera, in depth, the drawing is pulled (D3DRS_DEPTHBIAS does not reach a shader's own depth).
void useShaders(bool skinned, float pull)
{
    const bool log = logDepth();
    stateManagerSetVertexShader(skinned ? (log ? s_resources.skinnedLogVS : s_resources.skinnedVS)
                                        : (log ? s_resources.lineLogVS : s_resources.lineVS));
    stateManagerSetPixelShader(log ? s_resources.colourLogPS : s_resources.colourPS);
    if (log)
    {
        const float params[4] = { 1.0f / std::log(s_frame->logDepthFar + 1.0f) * std::log(2.0f), pull,
                                  0.0f, 0.0f };
        stateManagerSetPixelShaderConstantF(1, params, 1);
    }
}

// How far the first pass of the players through walls pulls a logarithmic depth toward the camera:
// a few centimetres at 20 m, so that the soldiers win against their own depth.
const float logDepthPull = 0.0002f;

void drawSoldiers(const Mat4& viewProjection, bool coloured)
{
    for (int i = 0; i < s_notedCount; ++i)
    {
        if (coloured)
            setColour(s_frame->soldierColor[s_noted[i].soldier]);
        s_noted[i].mesh->drawDemoOverlay(viewProjection);
    }
}

void drawPlayersThroughWalls(const Mat4& viewProjection)
{
    useShaders(true, 0.0f);
    stateManagerSetRenderState(D3DRS_ZWRITEENABLE, FALSE);
    stateManagerSetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
    stateManagerSetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
    stateManagerSetRenderState(D3DRS_BLENDOP, D3DBLENDOP_ADD);

    if (depthHasStencil())
    {
        stateManagerClear(D3DCLEAR_STENCIL, 0, 1.0f, 0);

        // 1. Where the soldiers are seen: stencil 1, nothing drawn. Pulled a little toward the
        //    camera so that they win against their own depth.
        stateManagerSetRenderState(D3DRS_ZENABLE, D3DZB_TRUE);
        stateManagerSetRenderState(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
        stateManagerSetRenderState(D3DRS_COLORWRITEENABLE, 0);
        stateManagerSetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
        stateManagerSetRenderState(D3DRS_STENCILENABLE, TRUE);
        stateManagerSetRenderState(D3DRS_STENCILFUNC, D3DCMP_ALWAYS);
        stateManagerSetRenderState(D3DRS_STENCILREF, 1);
        stateManagerSetRenderState(D3DRS_STENCILMASK, 0xFF);
        stateManagerSetRenderState(D3DRS_STENCILWRITEMASK, 0xFF);
        stateManagerSetRenderState(D3DRS_STENCILPASS, D3DSTENCILOP_REPLACE);
        stateManagerSetRenderState(D3DRS_STENCILFAIL, D3DSTENCILOP_KEEP);
        stateManagerSetRenderState(D3DRS_STENCILZFAIL, D3DSTENCILOP_KEEP);
        stateManagerSetRenderState(D3DRS_DEPTHBIAS, floatBits(-0.00001f));
        stateManagerSetRenderState(D3DRS_SLOPESCALEDEPTHBIAS, floatBits(-1.0f));
        useShaders(true, logDepthPull);
        drawSoldiers(viewProjection, false);

        // 2. The rest of each soldier, through everything, once per pixel: only where the stencil
        //    is still 0, which the first colour to land there raises.
        stateManagerSetRenderState(D3DRS_ZENABLE, D3DZB_FALSE);
        stateManagerSetRenderState(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED
                                   | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
        stateManagerSetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
        stateManagerSetRenderState(D3DRS_STENCILFUNC, D3DCMP_EQUAL);
        stateManagerSetRenderState(D3DRS_STENCILREF, 0);
        stateManagerSetRenderState(D3DRS_STENCILPASS, D3DSTENCILOP_INCRSAT);
        stateManagerSetRenderState(D3DRS_DEPTHBIAS, 0);
        stateManagerSetRenderState(D3DRS_SLOPESCALEDEPTHBIAS, 0);
        useShaders(true, 0.0f);
        drawSoldiers(viewProjection, true);
    }
    else
    {
        stateManagerSetRenderState(D3DRS_ZENABLE, D3DZB_TRUE);
        stateManagerSetRenderState(D3DRS_ZFUNC, D3DCMP_GREATER);
        stateManagerSetRenderState(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED
                                   | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
        stateManagerSetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
        stateManagerSetRenderState(D3DRS_STENCILENABLE, FALSE);
        drawSoldiers(viewProjection, true);
    }
}

void addQuad(float*& out, const float a[3], const float b[3], const float c[3], const float d[3])
{
    const float* const corners[6] = { a, b, c, a, c, d };
    for (int i = 0; i < 6; ++i)
        for (int k = 0; k < 3; ++k)
            *out++ = corners[i][k];
}

float distance3(const float a[3], const float b[3])
{
    const float d[3] = { a[0] - b[0], a[1] - b[1], a[2] - b[2] };
    return std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
}

// The line as a band turned to the camera, as wide on screen near and far, and a square at its end;
// hidden where the world is in front of it.
void drawSightLine(const Mat4& viewProjection, const Mat4& camera)
{
    const float eye[3] = { camera.m[12], camera.m[13], camera.m[14] };
    const float* const from = s_frame->sightFrom;
    const float* const to = s_frame->sightTo;
    const float along[3] = { to[0] - from[0], to[1] - from[1], to[2] - from[2] };
    const float middle[3] = { (from[0] + to[0]) * 0.5f - eye[0], (from[1] + to[1]) * 0.5f - eye[1],
                              (from[2] + to[2]) * 0.5f - eye[2] };
    float side[3] = { along[1] * middle[2] - along[2] * middle[1],
                      along[2] * middle[0] - along[0] * middle[2],
                      along[0] * middle[1] - along[1] * middle[0] };
    const float sideLength = std::sqrt(side[0] * side[0] + side[1] * side[1] + side[2] * side[2]);
    if (sideLength < 1.0e-6f)
        return;
    for (int k = 0; k < 3; ++k)
        side[k] /= sideLength;

    const float fromWidth = lineHalfWidthPerMetre * distance3(from, eye);
    const float toWidth = lineHalfWidthPerMetre * distance3(to, eye);
    const float endSize = endHalfSizePerMetre * distance3(to, eye);
    float a[3], b[3], c[3], d[3];
    float vertices[lineVertices * 3];
    float* out = vertices;
    for (int k = 0; k < 3; ++k)
    {
        a[k] = from[k] - side[k] * fromWidth;
        b[k] = from[k] + side[k] * fromWidth;
        c[k] = to[k] + side[k] * toWidth;
        d[k] = to[k] - side[k] * toWidth;
    }
    addQuad(out, a, b, c, d);
    // The camera's right and up rows.
    for (int k = 0; k < 3; ++k)
    {
        const float right = camera.m[k] * endSize;
        const float up = camera.m[4 + k] * endSize;
        a[k] = to[k] - right - up;
        b[k] = to[k] + right - up;
        c[k] = to[k] + right + up;
        d[k] = to[k] - right + up;
    }
    addQuad(out, a, b, c, d);

    void* data = 0;
    if (FAILED(s_resources.lineBuffer->Lock(0, 0, &data, 0)) || !data)
        return;
    std::memcpy(data, vertices, sizeof(vertices));
    s_resources.lineBuffer->Unlock();

    useShaders(false, 0.0f);
    stateManagerSetVertexDeclaration(s_resources.lineDeclaration);
    stateManagerSetStreamSource(0, s_resources.lineBuffer, 0, 3 * sizeof(float));
    demoOverlaySetObjectToClip(viewProjection.m);
    setColour(s_frame->sightColor);
    stateManagerSetRenderState(D3DRS_ZENABLE, D3DZB_TRUE);
    stateManagerSetRenderState(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
    stateManagerSetRenderState(D3DRS_ZWRITEENABLE, FALSE);
    stateManagerSetRenderState(D3DRS_STENCILENABLE, FALSE);
    stateManagerSetRenderState(D3DRS_DEPTHBIAS, 0);
    stateManagerSetRenderState(D3DRS_SLOPESCALEDEPTHBIAS, 0);
    stateManagerSetRenderState(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED
                               | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
    stateManagerSetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    stateManagerSetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
    stateManagerSetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
    stateManagerSetRenderState(D3DRS_BLENDOP, D3DBLENDOP_ADD);
    rendererDrawPrimitive(lineVertices / 3, D3DPT_TRIANGLELIST, 0);
}

} // anonymous namespace

void demoOverlayNoteSkinnedMesh(void* skinnedMesh, const void* ownerObject)
{
    const DemoOverlayFrame* const frame = currentFrame();
    if (!frame || !frame->soldierCount || !ownerObject)
        return;
    for (int i = 0; i < frame->soldierCount; ++i)
    {
        if (frame->soldiers[i] != ownerObject)
            continue;
        geom::SkinnedMesh* const mesh = static_cast<geom::SkinnedMesh*>(skinnedMesh);
        for (int n = 0; n < s_notedCount; ++n)
            if (s_noted[n].mesh == mesh)                  // drawn twice this frame (a reflection)
                return;
        if (s_notedCount < maxNotedMeshes)
        {
            s_noted[s_notedCount].mesh = mesh;
            s_noted[s_notedCount].soldier = i;
            ++s_notedCount;
        }
        return;
    }
}

void demoOverlaySetObjectToClip(const float* m)
{
    float columns[16];
    for (int k = 0; k < 4; ++k)
    {
        columns[4 * k + 0] = m[k];
        columns[4 * k + 1] = m[4 + k];
        columns[4 * k + 2] = m[8 + k];
        columns[4 * k + 3] = m[12 + k];
    }
    stateManagerSetVertexShaderConstantF(objectToClipRegister, columns, 4);
}

void demoOverlaySetBones(const float* const* bones, unsigned int count)
{
    if (count > maxBones)
        count = maxBones;
    if (!count)
        return;
    float columns[maxBones * 12];
    for (unsigned int b = 0; b < count; ++b)
    {
        const float* const m = bones[b];
        for (int k = 0; k < 3; ++k)
        {
            columns[12 * b + 4 * k + 0] = m ? m[k] : 0.0f;
            columns[12 * b + 4 * k + 1] = m ? m[4 + k] : 0.0f;
            columns[12 * b + 4 * k + 2] = m ? m[8 + k] : 0.0f;
            columns[12 * b + 4 * k + 3] = m ? m[12 + k] : 0.0f;
        }
    }
    stateManagerSetVertexShaderConstantF(bonesRegister, columns, 3 * count);
}

void demoOverlayDraw()
{
    const DemoOverlayFrame* const frame = currentFrame();
    if (!frame)
        return;
    const bool walls = s_notedCount > 0;
    if (!walls && !frame->sightLine)
        return;
    IRenderView* const view = rendererGetRenderViewDup();
    if (!view || !ensureResources())
        return;
    const Mat4 viewProjection = s_worldViewTaken ? s_worldViewProjection : *view->getViewProjectionMatrixPtr();
    const Mat4 camera = s_worldViewTaken ? s_worldCamera : *view->getViewMatrixPtr();

    float savedVertex[usedVertexRegisters * 4];
    float savedPixel[8];
    stateManagerGetVertexShaderConstantF(0, savedVertex, usedVertexRegisters);
    stateManagerGetPixelShaderConstantF(0, savedPixel, 2);
    IDirect3DVertexShader9* const savedVS =
        static_cast<IDirect3DVertexShader9*>(stateManagerCurrentVertexShader());
    IDirect3DPixelShader9* const savedPS =
        static_cast<IDirect3DPixelShader9*>(stateManagerCurrentPixelShader());

    stateManagerPush();
    stateManagerSetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
    stateManagerSetRenderState(D3DRS_FILLMODE, D3DFILL_SOLID);
    stateManagerSetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
    stateManagerSetRenderState(D3DRS_FOGENABLE, FALSE);
    if (walls)
        drawPlayersThroughWalls(viewProjection);
    if (frame->sightLine)
        drawSightLine(viewProjection, camera);
    stateManagerPop();

    stateManagerSetVertexShaderConstantF(0, savedVertex, usedVertexRegisters);
    stateManagerSetPixelShaderConstantF(0, savedPixel, 2);
    stateManagerSetVertexShader(savedVS);
    stateManagerSetPixelShader(savedPS);
}

} // namespace dx9rend
} // namespace hfe
} // namespace dice

#endif // BF2_IMAGE_RENDDX9
