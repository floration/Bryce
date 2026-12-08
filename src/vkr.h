#pragma once
#ifndef VK_USE_PLATFORM_WIN32_KHR
#define VK_USE_PLATFORM_WIN32_KHR
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <vulkan/vulkan.h>
#include <vector>
#include <map>
#include <string>
#include <cstdint>
#include "bmath.h"

void logf(const char* fmt, ...);
void fatal(const char* msg);
std::string exeDir();
std::string dataDir();  // saves, settings and the log: the exe's folder, or %APPDATA%\\Bryce\\ when that can't be written to

struct Vertex { float px, py, pz, nx, ny, nz, r, g, b, u = 0, v = 0, tile = 0; };
// Terrain vertex, 20 bytes: position, one packed word p: u 0-8 and v 9-18 (in 1/16 of a tile, so built pieces
// show the part of the texture they cover), sky light 19-22, block light 23-26, face shade index 27-29; and the
// atlas tile t (up to 2,048 tiles). The distant terrain (lod.cpp) packs p its own way and leaves t at 0.
struct TVertex { float x, y, z; uint32_t p; uint32_t t = 0; };
// One terrain draw: quads [first, first + quads) of a terrain mesh (quads ~0u: to its end). Terrain meshes hold
// positions local to their chunk or tile; ox, oy, oz place it relative to the render origin (a push constant).
struct TDraw { int mesh; uint32_t first, quads; float ox = 0, oy = 0, oz = 0; };
// 16x16 block textures in a 16x16-tile atlas.
enum Tile { TL_GRASS_TOP, TL_GRASS_SIDE, TL_DIRT, TL_SAND, TL_STONE, TL_SNOW, TL_SNOW_SIDE, TL_PLANKS, TL_BRICKS, TL_LOG_SIDE,
            TL_LOG_TOP, TL_LEAVES, TL_CACTUS, TL_CHEST_SIDE, TL_CHEST_FRONT, TL_CHEST_TOP, TL_BIRCH_SIDE, TL_NEEDLES,
            TL_ORE_COPPER, TL_ORE_IRON, TL_ORE_GOLD, TL_ORE_CRYSTAL, TL_ORE_RUBY,
            // cut-out plant sprites (alpha 0 = empty)
            TL_TALLGRASS, TL_FLOWER_YELLOW, TL_FLOWER_RED, TL_FLOWER_PURPLE, TL_FLOWER_WHITE, TL_FLOWER_ORANGE, TL_FLOWER_BLUE, TL_BUSH, TL_REED,
            TL_FURNACE_SIDE, TL_FURNACE_FRONT, TL_FURNACE_TOP,
            TL_COBBLE, TL_SMOOTH_STONE, TL_CLAY, TL_GLASS, TL_GRAVEL, TL_RED_BRICKS, TL_LADDER,
            TL_SAPLING,
            // machines: side, front, top triples (the shader picks front/top from the object normal)
            TL_GEN_SIDE, TL_GEN_FRONT, TL_GEN_TOP, TL_MINER_SIDE, TL_MINER_FRONT, TL_MINER_TOP,
            TL_PLACER_SIDE, TL_PLACER_FRONT, TL_PLACER_TOP, TL_SOLAR_SIDE, TL_SOLAR_FRONT, TL_SOLAR_TOP, TL_HOPPER,
            TL_BONE_SIDE, TL_BONE_TOP,
            TL_COPPER_BLOCK, TL_IRON_BLOCK, TL_GOLD_BLOCK, TL_CRYSTAL_BLOCK, TL_RUBY_BLOCK,
            TL_QUARRY_SIDE, TL_QUARRY_FRONT, TL_QUARRY_TOP,
            // connected glass: TL_GLASS_CT + mask of borders still drawn (1 top, 2 bottom, 4 left, 8 right)
            TL_GLASS_CT, TL_GLASS_CT_END = TL_GLASS_CT + 15,
            TL_RED_SAND, TL_REDWOOD_SIDE, TL_PALM_SIDE, TL_SMOKED_WOOD, TL_TNT_SIDE, TL_TNT_TOP, TL_LAVA, TL_COUNT };
// Paint every tile of the block atlas (256 x atlasRows(); atlas.cpp).
int atlasRows();
void paintBlockAtlas(std::vector<uint8_t>& px);
// mat: x = gloss (0..1), y = reflectivity, z = emissive, w = material type (0 solid, 1 water, 2 terrain)
struct Instance { float m[16]; float col[4]; float mat[4]; };
struct HudVert { float x, y, u, v, r, g, b, a; };
// The colour filter for colour-blind players (Access tab): moves the difference a red-, green- or blue-weak eye
// can't see into colours it can (daltonizing, after Fidaner, Lin and Ozguven). The same sums run in the shaders
// (common.glsl colourFilter) for the world and here for the interface. mode 0 = off.
inline void colourFilter(float& r, float& g, float& b, int mode, float k) {
    if (mode <= 0 || mode > 3 || k <= 0) return;
    float L = 17.8824f * r + 43.5161f * g + 4.11935f * b, M = 3.45565f * r + 27.1554f * g + 3.86714f * b, S = 0.0299566f * r + 0.184309f * g + 1.46709f * b;
    float l = L, m = M, s = S;
    if (mode == 1) l = 2.02344f * M - 2.52581f * S;
    else if (mode == 2) m = 0.494207f * L + 1.24827f * S;
    else s = -0.395913f * L + 0.801109f * M;
    float sr = 0.0809444479f * l - 0.130504409f * m + 0.116721066f * s;
    float sg = -0.0102485335f * l + 0.0540193266f * m - 0.113614708f * s;
    float sb = -0.000365296938f * l - 0.00412161469f * m + 0.693511405f * s;
    float er = r - sr, eg = g - sg, eb = b - sb;
    if (mode == 3) { r += k * (er + 0.7f * eb); g += k * (eg + 0.7f * eb); }  // (blue-weak: the lost blue into red and green)
    else { g += k * (0.7f * er + eg); b += k * (0.7f * er + eb); }
    auto cl = [](float v) { return v < 0 ? 0.0f : v > 1 ? 1.0f : v; };
    r = cl(r); g = cl(g); b = cl(b);
}
struct FrameUBO {
    m4 vp, ivp;
    v4 cam;     // xyz camera position, w view distance
    v4 sun;     // xyz direction to sun
    v4 sunCol;
    v4 fogCol;  // horizon colour
    v4 skyTop;
    v4 params;  // x time, y fog density, z screen width, w screen height
    v4 sunDir;  // xyz true sun direction, w sun intensity for the sky
    v4 moon;    // xyz moon direction, w exposure
    v4 atmo;    // x time of day, y night, z cloud coverage, w cloud drift time
    v4 horizon[16];
    m4 lightVP;  // sun/moon shadow map projection
    v4 shadow;   // x enabled, y half extent, z texel size in world units
    v4 cloudSun; // light colour reaching the cloud layer (sun or moon)
    v4 cloudA[10];  // per cloud type: cover (after weather), density, altitude, thickness
    v4 cloudB[10];  // scale, erosion, warp, softness
    v4 cloudC[10];  // stretch, wind, light absorption, type
    v4 skyP[9];    // sky settings (see sky.cpp)
    v4 lightPos[32];  // point lights: xyz position, w radius
    v4 lightCol[32];  // rgb colour * intensity
    v4 lightInfo;     // x count
    m4 vpFar;         // projection for the distant terrain (its own depth range, drawn first)
    v4 org;           // the render origin (positions above are relative to it): xy its x, z; zw the same wrapped to 0..4095
    v4 access;        // x colour filter (0 off, 1 red-weak, 2 green-weak, 3 blue-weak), y its strength 0..1
};

enum MeshId { MESH_SPHERE, MESH_CUBE, MESH_CYL, MESH_CONE, MESH_OCTA, MESH_TORUS, MESH_ROCK, MESH_QUAD, MESH_COUNT };

struct DrawLists {
    std::vector<Instance> opaque[MESH_COUNT];
    std::vector<Instance> blend[MESH_COUNT];
    std::vector<Instance> view[MESH_COUNT];
    std::vector<HudVert> hud;
    void clear() {
        for (auto& v : opaque) v.clear();
        for (auto& v : blend) v.clear();
        for (auto& v : view) v.clear();
        hud.clear();
    }
};

constexpr uint32_t MAX_TERRAIN_QUADS = 1u << 18;  // per chunk mesh
constexpr uint32_t MAX_INST = 1 << 18;
constexpr uint32_t MAX_HUD = 1 << 19;
constexpr int FRAMES = 2;
constexpr uint32_t SHADOW_RES = 4096;

struct GpuBuf { VkBuffer buf = VK_NULL_HANDLE; VkDeviceMemory mem = VK_NULL_HANDLE; void* map = nullptr; };

struct Renderer {
    double lastFenceMs = 0, lastAcquireMs = 0;  // profiling: time spent waiting on the GPU and the swapchain
    // GPU time per pass (ms) of the last finished frame: sky (half res), shadow, terrain, objects, sky composite,
    // transparent + held, HUD
    static constexpr int TS = 8;
    double gpuMs[TS - 1] = {};
    VkQueryPool tsPool = VK_NULL_HANDLE;
    float tsPeriod = 1;
    bool tsUsed[FRAMES] = {};
    // public info
    uint32_t width = 0, height = 0;
    uint64_t frameNo = 0;
    int fontCellW = 24, fontCellH = 36, fontAdvance = 16, atlasW = 1024, atlasH = 1200;
    static constexpr int fontCols = 42;   // Consolas glyphs a row (glyphs.h order: 425 of them, 11 rows)
    static constexpr int hudFontY = 400;  // the HUD font's glyphs (Fira Sans Condensed, hudfont_data.h) sit below the Consolas ones

    bool init(HWND hwnd, HINSTANCE hi, bool validate);
    void shutdown();
    void requestResize() { needResize = true; }
    // Terrain chunk meshes: quads (4 vertices each), one buffer per chunk; freeing is deferred until the GPU is done.
    int uploadTerrain(const TVertex* v, uint32_t vertCount);
    void releaseTerrain(int id);
    void render(const FrameUBO& ubo, const std::vector<TDraw>& slots, const std::vector<TDraw>& cutSlots, const std::vector<TDraw>& lodSlots, const std::vector<TDraw>& shadowSlots, DrawLists& dl);

    // internals
    HWND hwnd{};
    bool needResize = false, validation = false, vsync = true;
    std::string capturePath;  // when set, the next frame is saved as a BMP
    VkInstance instance{};
    VkDebugUtilsMessengerEXT messenger{};
    VkSurfaceKHR surface{};
    VkPhysicalDevice phys{};
    VkPhysicalDeviceMemoryProperties memProps{};
    VkDevice device{};
    VkQueue queue{};
    uint32_t qfam = 0;
    VkSwapchainKHR swapchain{};
    VkFormat format{};
    VkExtent2D extent{};
    std::vector<VkImage> images;
    std::vector<VkImageView> views;
    std::vector<VkFramebuffer> framebuffers;
    std::vector<VkSemaphore> renderDone;
    VkImage depthImg{};
    VkDeviceMemory depthMem{};
    VkImageView depthView{};
    VkRenderPass renderPass{};
    VkDescriptorSetLayout dsl{};
    VkPipelineLayout layout{};
    VkPipeline pLod{}, pSkyFirst{}, pTerrainCut{}, pTerrain{}, pObj{}, pBlend{}, pSky{}, pHud{};
    // shadow map
    VkImage shadowImg{};
    VkDeviceMemory shadowMem{};
    VkImageView shadowView{};
    VkSampler shadowSampler{};
    VkRenderPass shadowPass{};
    VkFramebuffer shadowFB{};
    VkPipeline pShadowT{}, pShadowO{};
    void createShadow();
    // half-resolution sky target (the expensive sky/cloud shader runs at 1/4 the pixels)
    VkImage skyImg{};
    VkDeviceMemory skyMem{};
    VkImageView skyView{};
    VkRenderPass skyPass{};
    VkFramebuffer skyFB{};
    VkPipeline pSkyHalf{};
    uint32_t skyW = 0, skyH = 0;
    void createSkyTarget();
    void destroySkyTarget();
    void bindSkyDescriptor();
    VkPipeline makeShadowPipeline(const char* vs, int kind);
    VkCommandPool pool{};
    VkDescriptorPool dpool{};
    VkSampler sampler{};
    VkImage atlasImg{};
    VkDeviceMemory atlasMem{};
    VkImageView atlasView{};
    VkSampler atlasSampler{};
    bool aniso = false;  // anisotropic filtering available (and enabled)
    std::vector<uint8_t> blockPx;  // CPU copy of the block atlas (256 x ATLAS_H RGBA, 16 tiles a row, 128 = 1.0) for HUD icons
    void createAtlas();
    VkImage fontImg{};
    VkDeviceMemory fontMem{};
    VkImageView fontView{};
    GpuBuf quadIB, meshVB, meshIB;
    // Terrain meshes live in a few big buffers (arenas) rather than one GPU allocation each: drivers cap the
    // number of allocations (often 4096), and thousands of chunks plus distant terrain would pass it.
    struct Arena { GpuBuf vb; std::map<uint32_t, uint32_t> freeQ; };  // free ranges: first quad -> quad count
    static constexpr uint32_t ARENA_QUADS = 1u << 20;  // 64 MB of 16-byte vertices
    std::vector<Arena> arenas;
    struct TMesh { int arena = -1; uint32_t first = 0, quads = 0; bool live = false; };
    void freeTerrainRange(TMesh& t);
    std::vector<TMesh> tmeshes;
    std::vector<int> tfree;
    std::vector<std::pair<int, uint64_t>> tdead;
    void drawTerrain(VkCommandBuffer cmd, const std::vector<TDraw>& draws);
    struct MeshInfo { uint32_t firstIndex, indexCount; int32_t vertexOffset; } meshes[MESH_COUNT]{};
    struct Frame {
        VkCommandBuffer cmd;
        VkSemaphore imgAvail;
        VkFence fence;
        GpuBuf ubo, inst, hud;
        GpuBuf stage;  // this frame's terrain uploads on their way to video memory
        VkDeviceSize stageSize = 0;
        VkDescriptorSet ds;
    } frames[FRAMES]{};
    int cur = 0;

    uint32_t memType(uint32_t bits, VkMemoryPropertyFlags want, VkMemoryPropertyFlags fallback);
    GpuBuf makeBuffer(VkDeviceSize size, VkBufferUsageFlags usage, bool preferDevice);
    GpuBuf makeDeviceBuffer(VkDeviceSize size, VkBufferUsageFlags usage);  // video memory only, not mapped
    // Terrain uploads wait here (CPU side) and are copied to video memory at the start of the next frame.
    struct PendingCopy { int arena; VkDeviceSize src, dst, size; };
    std::vector<uint8_t> pendData;
    std::vector<PendingCopy> pendCopies;
    void createSwapchain();
    void destroySwapchain();
    void recreateSwapchain();
    VkShaderModule loadShader(const char* name);
    VkPipeline makePipeline(const char* vs, const char* fs, int kind, bool blend, bool depthTest, bool depthWrite, VkRenderPass pass = VK_NULL_HANDLE, bool cullBack = false, int cutout = 1);
    void createFont();
    void createMeshes();
};
