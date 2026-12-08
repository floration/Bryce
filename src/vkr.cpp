// Vulkan renderer: swapchain, pipelines, procedural meshes, font atlas, per-frame drawing.
#include "vkr.h"
#include "atlas_data.h"
#define HUDFONT_PIXELS
#include "hudfont_data.h"
#include "glyphs.h"
#include <cmath>
#include <cstdio>
#include <cstdarg>
#include <cstring>
#include <algorithm>

static FILE* g_log = nullptr;

std::string exeDir() {
    char p[MAX_PATH];
    GetModuleFileNameA(nullptr, p, MAX_PATH);
    std::string s(p);
    return s.substr(0, s.find_last_of("\\/") + 1);
}

// Copies a folder (and everything in it) into another, leaving files already there alone.
static void copyTree(const std::string& from, const std::string& to) {
    CreateDirectoryA(to.c_str(), nullptr);
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA((from + "*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        std::string n = fd.cFileName;
        if (n == "." || n == "..") continue;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) copyTree(from + n + "\\", to + n + "\\");
        else CopyFileA((from + n).c_str(), (to + n).c_str(), TRUE);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
}

// Where saves, settings and the log go.
// A release build (build.bat -Release): always %APPDATA%\Bryce\, so the game can sit anywhere (Program Files, a
// read-only zip folder). The first time, worlds and settings from a folder next to the exe (an earlier playtest build)
// are copied over; the originals stay where they were.
// A dev build: next to the exe when that folder can be written to (as it always has), otherwise %APPDATA%\Bryce\.
std::string dataDir() {
    static std::string d;
    if (!d.empty()) return d;
    d = exeDir();
#ifndef BRYCE_RELEASE
    std::string probe = d + "bryce_write_test.tmp";
    if (FILE* f = fopen(probe.c_str(), "w")) { fclose(f); DeleteFileA(probe.c_str()); return d; }
#endif
    const char* app = getenv("APPDATA");
    if (app && *app) {
        std::string ad = std::string(app) + "\\Bryce\\";
        CreateDirectoryA(ad.c_str(), nullptr);
#ifdef BRYCE_RELEASE
        if (GetFileAttributesA((ad + "saves").c_str()) == INVALID_FILE_ATTRIBUTES) {  // (first run of a release)
            if (GetFileAttributesA((d + "saves").c_str()) != INVALID_FILE_ATTRIBUTES) copyTree(d + "saves\\", ad + "saves\\");
            CopyFileA((d + "settings.ini").c_str(), (ad + "settings.ini").c_str(), TRUE);
            WIN32_FIND_DATAA fd;
            HANDLE h = FindFirstFileA((d + "codex_*.txt").c_str(), &fd);  // (the field guide's sightings, one file a world)
            if (h != INVALID_HANDLE_VALUE) {
                do CopyFileA((d + fd.cFileName).c_str(), (ad + fd.cFileName).c_str(), TRUE);
                while (FindNextFileA(h, &fd));
                FindClose(h);
            }
            CreateDirectoryA((ad + "saves").c_str(), nullptr);
        }
#endif
        d = ad;
    }
    return d;
}

void logf(const char* fmt, ...) {
    if (!g_log) g_log = fopen((dataDir() + "bryce_log.txt").c_str(), "w");
    char buf[2048];
    va_list a;
    va_start(a, fmt);
    vsnprintf(buf, sizeof buf, fmt, a);
    va_end(a);
    OutputDebugStringA(buf);
    if (g_log) { fputs(buf, g_log); fflush(g_log); }
}

void fatal(const char* msg) {
    logf("FATAL: %s\n", msg);
    MessageBoxA(nullptr, msg, "Bryce - fatal error", MB_ICONERROR);
    ExitProcess(1);
}

static void vkcheck(VkResult r, const char* what, int line) {
    if (r < 0) {
        char b[600];
        snprintf(b, sizeof b, "Vulkan call failed (%d)\n%s\nvkr.cpp line %d", (int)r, what, line);
        fatal(b);
    }
}
#define VK(x) vkcheck((x), #x, __LINE__)

static VKAPI_ATTR VkBool32 VKAPI_CALL debugCb(VkDebugUtilsMessageSeverityFlagBitsEXT sev, VkDebugUtilsMessageTypeFlagsEXT,
                                              const VkDebugUtilsMessengerCallbackDataEXT* d, void*) {
    if (sev >= VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT) logf("[vulkan] %s\n", d->pMessage);
    return VK_FALSE;
}

uint32_t Renderer::memType(uint32_t bits, VkMemoryPropertyFlags want, VkMemoryPropertyFlags fallback) {
    for (int pass = 0; pass < 2; pass++) {
        VkMemoryPropertyFlags f = pass == 0 ? want : fallback;
        for (uint32_t i = 0; i < memProps.memoryTypeCount; i++)
            if ((bits & (1u << i)) && (memProps.memoryTypes[i].propertyFlags & f) == f) return i;
    }
    fatal("No suitable GPU memory type");
    return 0;
}

GpuBuf Renderer::makeBuffer(VkDeviceSize size, VkBufferUsageFlags usage, bool preferDevice) {
    GpuBuf b;
    VkBufferCreateInfo ci{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
    ci.size = size;
    ci.usage = usage;
    VK(vkCreateBuffer(device, &ci, nullptr, &b.buf));
    VkMemoryRequirements req;
    vkGetBufferMemoryRequirements(device, b.buf, &req);
    VkMemoryPropertyFlags host = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
    VkMemoryAllocateInfo ai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
    ai.allocationSize = req.size;
    ai.memoryTypeIndex = memType(req.memoryTypeBits, preferDevice ? (host | VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT) : host, host);
    if (vkAllocateMemory(device, &ai, nullptr, &b.mem) != VK_SUCCESS) {
        ai.memoryTypeIndex = memType(req.memoryTypeBits, host, host);  // small BAR: fall back to system memory
        VK(vkAllocateMemory(device, &ai, nullptr, &b.mem));
    }
    VK(vkBindBufferMemory(device, b.buf, b.mem, 0));
    VK(vkMapMemory(device, b.mem, 0, VK_WHOLE_SIZE, 0, &b.map));
    return b;
}

GpuBuf Renderer::makeDeviceBuffer(VkDeviceSize size, VkBufferUsageFlags usage) {
    GpuBuf b;
    VkBufferCreateInfo ci{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
    ci.size = size;
    ci.usage = usage;
    VK(vkCreateBuffer(device, &ci, nullptr, &b.buf));
    VkMemoryRequirements req;
    vkGetBufferMemoryRequirements(device, b.buf, &req);
    VkMemoryAllocateInfo ai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
    ai.allocationSize = req.size;
    ai.memoryTypeIndex = memType(req.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, 0);
    VK(vkAllocateMemory(device, &ai, nullptr, &b.mem));
    VK(vkBindBufferMemory(device, b.buf, b.mem, 0));
    return b;
}

static void freeBuf(VkDevice d, GpuBuf& b) {
    if (b.buf) vkDestroyBuffer(d, b.buf, nullptr);
    if (b.mem) vkFreeMemory(d, b.mem, nullptr);
    b = {};
}

bool Renderer::init(HWND hw, HINSTANCE hi, bool validate) {
    hwnd = hw;
    VkApplicationInfo ai{VK_STRUCTURE_TYPE_APPLICATION_INFO};
    ai.pApplicationName = "Bryce";
    ai.apiVersion = VK_API_VERSION_1_1;
    std::vector<const char*> exts = {VK_KHR_SURFACE_EXTENSION_NAME, VK_KHR_WIN32_SURFACE_EXTENSION_NAME};
    std::vector<const char*> layers;
    if (validate) {
        uint32_t n = 0;
        vkEnumerateInstanceLayerProperties(&n, nullptr);
        std::vector<VkLayerProperties> lp(n);
        vkEnumerateInstanceLayerProperties(&n, lp.data());
        for (auto& l : lp)
            if (!strcmp(l.layerName, "VK_LAYER_KHRONOS_validation")) validation = true;
        if (validation) {
            layers.push_back("VK_LAYER_KHRONOS_validation");
            exts.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
        } else logf("Validation layer requested but not found\n");
    }
    VkInstanceCreateInfo ici{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
    ici.pApplicationInfo = &ai;
    ici.enabledExtensionCount = (uint32_t)exts.size();
    ici.ppEnabledExtensionNames = exts.data();
    ici.enabledLayerCount = (uint32_t)layers.size();
    ici.ppEnabledLayerNames = layers.data();
    if (vkCreateInstance(&ici, nullptr, &instance) != VK_SUCCESS)
        fatal("Bryce could not start Vulkan.\n\nBryce needs a graphics card that supports Vulkan 1.1 or newer. Please update your graphics driver (NVIDIA, AMD or Intel) and try again.");
    if (validation) {
        auto fn = (PFN_vkCreateDebugUtilsMessengerEXT)vkGetInstanceProcAddr(instance, "vkCreateDebugUtilsMessengerEXT");
        VkDebugUtilsMessengerCreateInfoEXT mci{VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT};
        mci.messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
        mci.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;
        mci.pfnUserCallback = debugCb;
        if (fn) fn(instance, &mci, nullptr, &messenger);
    }
    VkWin32SurfaceCreateInfoKHR sci{VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR};
    sci.hinstance = hi;
    sci.hwnd = hw;
    VK(vkCreateWin32SurfaceKHR(instance, &sci, nullptr, &surface));

    uint32_t n = 0;
    vkEnumeratePhysicalDevices(instance, &n, nullptr);
    if (!n) fatal("No graphics card with Vulkan support was found.\n\nBryce needs a graphics card that supports Vulkan 1.1 or newer. Please update your graphics driver and try again.");
    std::vector<VkPhysicalDevice> pds(n);
    vkEnumeratePhysicalDevices(instance, &n, pds.data());
    int best = -1;
    for (auto pd : pds) {
        uint32_t qn = 0;
        vkGetPhysicalDeviceQueueFamilyProperties(pd, &qn, nullptr);
        std::vector<VkQueueFamilyProperties> qp(qn);
        vkGetPhysicalDeviceQueueFamilyProperties(pd, &qn, qp.data());
        for (uint32_t i = 0; i < qn; i++) {
            VkBool32 present = VK_FALSE;
            vkGetPhysicalDeviceSurfaceSupportKHR(pd, i, surface, &present);
            if ((qp[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) && present) {
                VkPhysicalDeviceProperties pr;
                vkGetPhysicalDeviceProperties(pd, &pr);
                int score = pr.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU ? 3 : pr.deviceType == VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU ? 2 : 1;
                if (score > best) { best = score; phys = pd; qfam = i; }
                break;
            }
        }
    }
    if (!phys) fatal("No GPU can present to this window");
    VkPhysicalDeviceProperties pr;
    vkGetPhysicalDeviceProperties(phys, &pr);
    logf("GPU: %s\n", pr.deviceName);
    vkGetPhysicalDeviceMemoryProperties(phys, &memProps);

    float prio = 1.0f;
    VkDeviceQueueCreateInfo qci{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
    qci.queueFamilyIndex = qfam;
    qci.queueCount = 1;
    qci.pQueuePriorities = &prio;
    const char* dext[] = {VK_KHR_SWAPCHAIN_EXTENSION_NAME};
    VkPhysicalDeviceFeatures have{}, feats{};
    vkGetPhysicalDeviceFeatures(phys, &have);
    aniso = have.samplerAnisotropy == VK_TRUE;
    feats.samplerAnisotropy = have.samplerAnisotropy;
    VkDeviceCreateInfo dci{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
    dci.queueCreateInfoCount = 1;
    dci.pQueueCreateInfos = &qci;
    dci.enabledExtensionCount = 1;
    dci.ppEnabledExtensionNames = dext;
    dci.pEnabledFeatures = &feats;
    VK(vkCreateDevice(phys, &dci, nullptr, &device));
    vkGetDeviceQueue(device, qfam, 0, &queue);

    // Surface format (decided once; render pass depends on it).
    uint32_t fn = 0;
    vkGetPhysicalDeviceSurfaceFormatsKHR(phys, surface, &fn, nullptr);
    std::vector<VkSurfaceFormatKHR> fmts(fn);
    vkGetPhysicalDeviceSurfaceFormatsKHR(phys, surface, &fn, fmts.data());
    format = fmts[0].format;
    for (auto& f : fmts)
        if ((f.format == VK_FORMAT_B8G8R8A8_SRGB || f.format == VK_FORMAT_R8G8B8A8_SRGB) && f.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) { format = f.format; break; }

    // Render pass
    VkAttachmentDescription att[2]{};
    att[0].format = format;
    att[0].samples = VK_SAMPLE_COUNT_1_BIT;
    att[0].loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;  // every pixel is drawn (the sky fills the rest)
    att[0].storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    att[0].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    att[0].stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    att[0].initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    att[0].finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
    att[1].format = VK_FORMAT_D32_SFLOAT;
    att[1].samples = VK_SAMPLE_COUNT_1_BIT;
    att[1].loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    att[1].storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    att[1].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    att[1].stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    att[1].initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    att[1].finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
    VkAttachmentReference cref{0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL}, dref{1, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL};
    VkSubpassDescription sub{};
    sub.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    sub.colorAttachmentCount = 1;
    sub.pColorAttachments = &cref;
    sub.pDepthStencilAttachment = &dref;
    VkSubpassDependency dep{};
    dep.srcSubpass = VK_SUBPASS_EXTERNAL;
    dep.dstSubpass = 0;
    dep.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
    dep.dstStageMask = dep.srcStageMask;
    dep.srcAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
    dep.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT;
    VkRenderPassCreateInfo rpci{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO};
    rpci.attachmentCount = 2;
    rpci.pAttachments = att;
    rpci.subpassCount = 1;
    rpci.pSubpasses = &sub;
    rpci.dependencyCount = 1;
    rpci.pDependencies = &dep;
    VK(vkCreateRenderPass(device, &rpci, nullptr, &renderPass));

    createSwapchain();

    // Descriptor layout: UBO + font sampler
    createShadow();
    VkDescriptorSetLayoutBinding b[3]{};
    b[0].binding = 0;
    b[0].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    b[0].descriptorCount = 1;
    b[0].stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
    b[1].binding = 1;
    b[1].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    b[1].descriptorCount = 1;
    b[1].stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
    b[2].binding = 2;
    b[2].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    b[2].descriptorCount = 1;
    b[2].stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
    VkDescriptorSetLayoutBinding b3{};
    b3.binding = 3;
    b3.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    b3.descriptorCount = 1;
    b3.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
    VkDescriptorSetLayoutBinding b4 = b3;
    b4.binding = 4;
    VkDescriptorSetLayoutBinding ball[5] = {b[0], b[1], b[2], b3, b4};
    VkDescriptorSetLayoutCreateInfo dlci{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
    dlci.bindingCount = 5;
    dlci.pBindings = ball;
    VK(vkCreateDescriptorSetLayout(device, &dlci, nullptr, &dsl));
    VkPipelineLayoutCreateInfo plci{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    plci.setLayoutCount = 1;
    plci.pSetLayouts = &dsl;
    VkPushConstantRange pcr{VK_SHADER_STAGE_VERTEX_BIT, 0, 16};  // terrain: where the chunk or tile sits (TDraw::ox..oz)
    plci.pushConstantRangeCount = 1;
    plci.pPushConstantRanges = &pcr;
    VK(vkCreatePipelineLayout(device, &plci, nullptr, &layout));

    pSky = makePipeline("sky.vert.spv", "sky_composite.frag.spv", 2, false, true, false);  // upsampled sky, only where nothing was drawn
    if (!skyPass) { createSkyTarget(); destroySkyTarget(); }  // window may start minimised: make sure the pass exists
    pSkyHalf = makePipeline("sky.vert.spv", "sky.frag.spv", 2, false, false, false, skyPass);
    pTerrain = makePipeline("terrain.vert.spv", "lit.frag.spv", 0, false, true, true, VK_NULL_HANDLE, true, 0);  // solid: early depth
    pLod = makePipeline("lod.vert.spv", "lit.frag.spv", 0, false, true, true, VK_NULL_HANDLE, true, 0);  // distant terrain
    pSkyFirst = makePipeline("sky.vert.spv", "sky_composite.frag.spv", 2, false, false, false);       // whole screen, first
    pTerrainCut = makePipeline("terrain.vert.spv", "lit.frag.spv", 0, false, true, true, VK_NULL_HANDLE, true, 1);  // plants (cut-out)
    pObj = makePipeline("object.vert.spv", "lit.frag.spv", 1, false, true, true);
    pBlend = makePipeline("object.vert.spv", "lit.frag.spv", 1, true, true, false);
    pHud = makePipeline("hud.vert.spv", "hud.frag.spv", 3, true, false, false);
    pShadowT = makeShadowPipeline("shadow_terrain.vert.spv", 0);
    pShadowO = makeShadowPipeline("shadow_object.vert.spv", 1);

    VkCommandPoolCreateInfo cpci{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
    cpci.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    cpci.queueFamilyIndex = qfam;
    VK(vkCreateCommandPool(device, &cpci, nullptr, &pool));
    {  // GPU timestamps for the per-pass profile
        VkPhysicalDeviceProperties pp;
        vkGetPhysicalDeviceProperties(phys, &pp);
        tsPeriod = pp.limits.timestampPeriod;
        VkQueryPoolCreateInfo qp{VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO};
        qp.queryType = VK_QUERY_TYPE_TIMESTAMP;
        qp.queryCount = TS * FRAMES;
        if (vkCreateQueryPool(device, &qp, nullptr, &tsPool) != VK_SUCCESS) tsPool = VK_NULL_HANDLE;
    }

    createFont();
    createAtlas();
    createMeshes();

    // Terrain: one big slot buffer, one shared index buffer.
    // Shared quad index buffer for terrain meshes.
    {
        std::vector<uint32_t> qi((size_t)MAX_TERRAIN_QUADS * 6);
        for (uint32_t q = 0; q < MAX_TERRAIN_QUADS; q++) {
            uint32_t b0 = q * 4;
            uint32_t* p = &qi[(size_t)q * 6];
            p[0] = b0; p[1] = b0 + 1; p[2] = b0 + 2; p[3] = b0; p[4] = b0 + 2; p[5] = b0 + 3;
        }
        quadIB = makeBuffer(qi.size() * 4, VK_BUFFER_USAGE_INDEX_BUFFER_BIT, true);
        memcpy(quadIB.map, qi.data(), qi.size() * 4);
    }

    VkDescriptorPoolSize ps[2] = {{VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, FRAMES}, {VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, FRAMES * 4}};
    VkDescriptorPoolCreateInfo dpci{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
    dpci.maxSets = FRAMES;
    dpci.poolSizeCount = 2;
    dpci.pPoolSizes = ps;
    VK(vkCreateDescriptorPool(device, &dpci, nullptr, &dpool));

    for (auto& F : frames) {
        VkCommandBufferAllocateInfo cai{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
        cai.commandPool = pool;
        cai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
        cai.commandBufferCount = 1;
        VK(vkAllocateCommandBuffers(device, &cai, &F.cmd));
        VkSemaphoreCreateInfo sci2{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
        VK(vkCreateSemaphore(device, &sci2, nullptr, &F.imgAvail));
        VkFenceCreateInfo fci{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
        fci.flags = VK_FENCE_CREATE_SIGNALED_BIT;
        VK(vkCreateFence(device, &fci, nullptr, &F.fence));
        F.ubo = makeBuffer(sizeof(FrameUBO), VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT, true);
        F.inst = makeBuffer((VkDeviceSize)MAX_INST * sizeof(Instance), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, true);
        F.hud = makeBuffer((VkDeviceSize)MAX_HUD * sizeof(HudVert), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, true);
        VkDescriptorSetAllocateInfo dai{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
        dai.descriptorPool = dpool;
        dai.descriptorSetCount = 1;
        dai.pSetLayouts = &dsl;
        VK(vkAllocateDescriptorSets(device, &dai, &F.ds));
        VkDescriptorBufferInfo dbi{F.ubo.buf, 0, sizeof(FrameUBO)};
        VkDescriptorImageInfo dii{sampler, fontView, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
        VkDescriptorImageInfo sii{shadowSampler, shadowView, VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL};
        VkWriteDescriptorSet w[3]{};
        w[0].sType = w[1].sType = w[2].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        w[0].dstSet = w[1].dstSet = w[2].dstSet = F.ds;
        w[2].dstBinding = 2;
        w[2].descriptorCount = 1;
        w[2].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        w[2].pImageInfo = &sii;
        w[0].dstBinding = 0;
        w[0].descriptorCount = 1;
        w[0].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
        w[0].pBufferInfo = &dbi;
        w[1].dstBinding = 1;
        w[1].descriptorCount = 1;
        w[1].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        w[1].pImageInfo = &dii;
        vkUpdateDescriptorSets(device, 3, w, 0, nullptr);
        VkDescriptorImageInfo aii{atlasSampler, atlasView, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
        VkWriteDescriptorSet wa{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
        wa.dstSet = F.ds;
        wa.dstBinding = 4;
        wa.descriptorCount = 1;
        wa.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        wa.pImageInfo = &aii;
        vkUpdateDescriptorSets(device, 1, &wa, 0, nullptr);
    }
    bindSkyDescriptor();
    return true;
}

void Renderer::createSwapchain() {
    VkSurfaceCapabilitiesKHR caps;
    VK(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(phys, surface, &caps));
    extent = caps.currentExtent;
    if (extent.width == 0xFFFFFFFF) {
        RECT r;
        GetClientRect(hwnd, &r);
        extent = {(uint32_t)r.right, (uint32_t)r.bottom};
    }
    width = extent.width;
    height = extent.height;
    if (!width || !height) return;  // minimised
    uint32_t count = std::max(caps.minImageCount + 1, 3u);
    if (caps.maxImageCount) count = std::min(count, caps.maxImageCount);
    VkSwapchainCreateInfoKHR ci{VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR};
    ci.surface = surface;
    ci.minImageCount = count;
    ci.imageFormat = format;
    ci.imageColorSpace = VK_COLOR_SPACE_SRGB_NONLINEAR_KHR;
    ci.imageExtent = extent;
    ci.imageArrayLayers = 1;
    ci.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | (caps.supportedUsageFlags & VK_IMAGE_USAGE_TRANSFER_SRC_BIT);
    ci.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
    ci.preTransform = caps.currentTransform;
    ci.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    ci.presentMode = VK_PRESENT_MODE_FIFO_KHR;
    if (!vsync) {  // prefer mailbox (no tearing), else immediate
        uint32_t pmn = 0;
        vkGetPhysicalDeviceSurfacePresentModesKHR(phys, surface, &pmn, nullptr);
        std::vector<VkPresentModeKHR> pms(pmn);
        vkGetPhysicalDeviceSurfacePresentModesKHR(phys, surface, &pmn, pms.data());
        for (auto pm : pms) if (pm == VK_PRESENT_MODE_IMMEDIATE_KHR) ci.presentMode = pm;
        for (auto pm : pms) if (pm == VK_PRESENT_MODE_MAILBOX_KHR) ci.presentMode = pm;
    }
    ci.clipped = VK_TRUE;
    VK(vkCreateSwapchainKHR(device, &ci, nullptr, &swapchain));
    uint32_t n = 0;
    vkGetSwapchainImagesKHR(device, swapchain, &n, nullptr);
    images.resize(n);
    vkGetSwapchainImagesKHR(device, swapchain, &n, images.data());
    views.resize(n);
    for (uint32_t i = 0; i < n; i++) {
        VkImageViewCreateInfo vci{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
        vci.image = images[i];
        vci.viewType = VK_IMAGE_VIEW_TYPE_2D;
        vci.format = format;
        vci.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
        VK(vkCreateImageView(device, &vci, nullptr, &views[i]));
    }
    // Depth
    VkImageCreateInfo ici{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    ici.imageType = VK_IMAGE_TYPE_2D;
    ici.format = VK_FORMAT_D32_SFLOAT;
    ici.extent = {extent.width, extent.height, 1};
    ici.mipLevels = 1;
    ici.arrayLayers = 1;
    ici.samples = VK_SAMPLE_COUNT_1_BIT;
    ici.tiling = VK_IMAGE_TILING_OPTIMAL;
    ici.usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
    VK(vkCreateImage(device, &ici, nullptr, &depthImg));
    VkMemoryRequirements req;
    vkGetImageMemoryRequirements(device, depthImg, &req);
    VkMemoryAllocateInfo mai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
    mai.allocationSize = req.size;
    mai.memoryTypeIndex = memType(req.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, 0);
    VK(vkAllocateMemory(device, &mai, nullptr, &depthMem));
    VK(vkBindImageMemory(device, depthImg, depthMem, 0));
    VkImageViewCreateInfo dvci{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
    dvci.image = depthImg;
    dvci.viewType = VK_IMAGE_VIEW_TYPE_2D;
    dvci.format = VK_FORMAT_D32_SFLOAT;
    dvci.subresourceRange = {VK_IMAGE_ASPECT_DEPTH_BIT, 0, 1, 0, 1};
    VK(vkCreateImageView(device, &dvci, nullptr, &depthView));
    framebuffers.resize(n);
    for (uint32_t i = 0; i < n; i++) {
        VkImageView a[2] = {views[i], depthView};
        VkFramebufferCreateInfo fci{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};
        fci.renderPass = renderPass;
        fci.attachmentCount = 2;
        fci.pAttachments = a;
        fci.width = extent.width;
        fci.height = extent.height;
        fci.layers = 1;
        VK(vkCreateFramebuffer(device, &fci, nullptr, &framebuffers[i]));
    }
    createSkyTarget();
    renderDone.resize(n);
    for (auto& s : renderDone) {
        VkSemaphoreCreateInfo sci{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
        VK(vkCreateSemaphore(device, &sci, nullptr, &s));
    }
}

void Renderer::destroySwapchain() {
    destroySkyTarget();
    for (auto f : framebuffers) vkDestroyFramebuffer(device, f, nullptr);
    for (auto v : views) vkDestroyImageView(device, v, nullptr);
    for (auto s : renderDone) vkDestroySemaphore(device, s, nullptr);
    framebuffers.clear();
    views.clear();
    renderDone.clear();
    images.clear();
    if (depthView) vkDestroyImageView(device, depthView, nullptr);
    if (depthImg) vkDestroyImage(device, depthImg, nullptr);
    if (depthMem) vkFreeMemory(device, depthMem, nullptr);
    depthView = VK_NULL_HANDLE;
    depthImg = VK_NULL_HANDLE;
    depthMem = VK_NULL_HANDLE;
    if (swapchain) vkDestroySwapchainKHR(device, swapchain, nullptr);
    swapchain = VK_NULL_HANDLE;
}

void Renderer::recreateSwapchain() {
    vkDeviceWaitIdle(device);
    destroySwapchain();
    createSwapchain();
    bindSkyDescriptor();
}

// Shaders are built into the exe (src\bryce.rc, an RCDATA resource each, named by file). A dev build reads a
// shaders folder next to the exe first, when there is one, so a shader can be changed without relinking.
VkShaderModule Renderer::loadShader(const char* name) {
    std::vector<uint32_t> code;
    size_t sz = 0;
#ifndef BRYCE_RELEASE
    if (FILE* f = fopen((exeDir() + "shaders\\" + name).c_str(), "rb")) {
        fseek(f, 0, SEEK_END);
        sz = (size_t)ftell(f);
        fseek(f, 0, SEEK_SET);
        code.resize((sz + 3) / 4);
        if (fread(code.data(), 1, sz, f) != sz) sz = 0;
        fclose(f);
    }
#endif
    if (!sz) {
        std::string rn = name;  // (the resource's name: sky.vert.spv is SKY_VERT_SPV)
        for (char& c : rn) c = c == '.' ? '_' : (char)toupper((unsigned char)c);
        HRSRC r = FindResourceA(nullptr, rn.c_str(), MAKEINTRESOURCEA(10));  // (RT_RCDATA)
        HGLOBAL g = r ? LoadResource(nullptr, r) : nullptr;
        const void* p = g ? LockResource(g) : nullptr;
        if (!p) fatal((std::string("Bryce is missing a part of itself (shader ") + name + ").\n\nPlease download the game again.").c_str());
        sz = SizeofResource(nullptr, r);
        code.resize((sz + 3) / 4);
        memcpy(code.data(), p, sz);
    }
    VkShaderModuleCreateInfo ci{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
    ci.codeSize = sz;
    ci.pCode = code.data();
    VkShaderModule m;
    VK(vkCreateShaderModule(device, &ci, nullptr, &m));
    return m;
}

// kind: 0 terrain, 1 instanced object, 2 sky (no input), 3 hud
VkPipeline Renderer::makePipeline(const char* vsName, const char* fsName, int kind, bool blend, bool depthTest, bool depthWrite, VkRenderPass pass, bool cullBack, int cutout) {
    VkShaderModule vs = loadShader(vsName), fs = loadShader(fsName);
    VkPipelineShaderStageCreateInfo st[2]{};
    st[0].sType = st[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    st[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
    st[0].module = vs;
    st[0].pName = "main";
    st[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    st[1].module = fs;
    st[1].pName = "main";
    VkSpecializationMapEntry se{0, 0, sizeof(int)};
    VkSpecializationInfo si{1, &se, sizeof(int), &cutout};
    st[1].pSpecializationInfo = &si;  // lit.frag: CUTOUT (other shaders ignore it)

    std::vector<VkVertexInputBindingDescription> binds;
    std::vector<VkVertexInputAttributeDescription> attrs;
    if (kind == 0) {  // terrain: packed 20-byte vertices
        binds.push_back({0, sizeof(TVertex), VK_VERTEX_INPUT_RATE_VERTEX});
        attrs.push_back({0, 0, VK_FORMAT_R32G32B32_SFLOAT, 0});
        attrs.push_back({1, 0, VK_FORMAT_R32_UINT, 12});
        attrs.push_back({2, 0, VK_FORMAT_R32_UINT, 16});
    }
    if (kind == 1) {
        binds.push_back({0, sizeof(Vertex), VK_VERTEX_INPUT_RATE_VERTEX});
        attrs.push_back({0, 0, VK_FORMAT_R32G32B32_SFLOAT, 0});
        attrs.push_back({1, 0, VK_FORMAT_R32G32B32_SFLOAT, 12});
        attrs.push_back({2, 0, VK_FORMAT_R32G32B32_SFLOAT, 24});
    }
    if (kind == 1) {
        binds.push_back({1, sizeof(Instance), VK_VERTEX_INPUT_RATE_INSTANCE});
        for (uint32_t i = 0; i < 6; i++) attrs.push_back({3 + i, 1, VK_FORMAT_R32G32B32A32_SFLOAT, i * 16});
    }
    if (kind == 3) {
        binds.push_back({0, sizeof(HudVert), VK_VERTEX_INPUT_RATE_VERTEX});
        attrs.push_back({0, 0, VK_FORMAT_R32G32_SFLOAT, 0});
        attrs.push_back({1, 0, VK_FORMAT_R32G32_SFLOAT, 8});
        attrs.push_back({2, 0, VK_FORMAT_R32G32B32A32_SFLOAT, 16});
    }
    VkPipelineVertexInputStateCreateInfo vi{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    vi.vertexBindingDescriptionCount = (uint32_t)binds.size();
    vi.pVertexBindingDescriptions = binds.data();
    vi.vertexAttributeDescriptionCount = (uint32_t)attrs.size();
    vi.pVertexAttributeDescriptions = attrs.data();
    VkPipelineInputAssemblyStateCreateInfo ia{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
    ia.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    VkPipelineViewportStateCreateInfo vp{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
    vp.viewportCount = 1;
    vp.scissorCount = 1;
    VkPipelineRasterizationStateCreateInfo rs{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
    rs.polygonMode = VK_POLYGON_MODE_FILL;
    rs.cullMode = cullBack ? VK_CULL_MODE_BACK_BIT : VK_CULL_MODE_NONE;  // terrain faces point outward, counter-clockwise
    rs.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
    rs.lineWidth = 1.0f;
    VkPipelineMultisampleStateCreateInfo ms{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
    ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
    VkPipelineDepthStencilStateCreateInfo ds{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};
    ds.depthTestEnable = depthTest;
    ds.depthWriteEnable = depthWrite;
    ds.depthCompareOp = VK_COMPARE_OP_LESS_OR_EQUAL;
    VkPipelineColorBlendAttachmentState cb{};
    cb.colorWriteMask = 0xF;
    if (blend) {
        cb.blendEnable = VK_TRUE;
        cb.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
        cb.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        cb.colorBlendOp = VK_BLEND_OP_ADD;
        cb.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
        cb.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        cb.alphaBlendOp = VK_BLEND_OP_ADD;
    }
    VkPipelineColorBlendStateCreateInfo cbs{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
    cbs.attachmentCount = 1;
    cbs.pAttachments = &cb;
    VkDynamicState dyn[2] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
    VkPipelineDynamicStateCreateInfo dys{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
    dys.dynamicStateCount = 2;
    dys.pDynamicStates = dyn;
    VkGraphicsPipelineCreateInfo ci{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
    ci.stageCount = 2;
    ci.pStages = st;
    ci.pVertexInputState = &vi;
    ci.pInputAssemblyState = &ia;
    ci.pViewportState = &vp;
    ci.pRasterizationState = &rs;
    ci.pMultisampleState = &ms;
    ci.pDepthStencilState = &ds;
    ci.pColorBlendState = &cbs;
    ci.pDynamicState = &dys;
    ci.layout = layout;
    ci.renderPass = pass ? pass : renderPass;
    VkPipeline p;
    VK(vkCreateGraphicsPipelines(device, VK_NULL_HANDLE, 1, &ci, nullptr, &p));
    vkDestroyShaderModule(device, vs, nullptr);
    vkDestroyShaderModule(device, fs, nullptr);
    return p;
}

// Render the glyphs of glyphs.h (ASCII, Latin, Cyrillic) with GDI (Consolas) into an alpha atlas, add the HUD font
// below it, and upload it.
void Renderer::createFont() {
    HDC dc = CreateCompatibleDC(nullptr);
    BITMAPINFO bi{};
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = atlasW;
    bi.bmiHeader.biHeight = -atlasH;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    void* bits = nullptr;
    HBITMAP bmp = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    HGDIOBJ oldB = SelectObject(dc, bmp);
    memset(bits, 0, atlasW * atlasH * 4);
    HFONT font = CreateFontA(-28, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, FIXED_PITCH | FF_MODERN, "Consolas");
    HGDIOBJ oldF = SelectObject(dc, font);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, RGB(255, 255, 255));
    TEXTMETRICA tm;
    GetTextMetricsA(dc, &tm);
    fontAdvance = tm.tmAveCharWidth;
    fontCellW = 24;
    fontCellH = 36;
    for (int idx = 0; idx < GLYPH_N; idx++) {
        int cx = (idx % fontCols) * fontCellW, cy = (idx / fontCols) * fontCellH;
        wchar_t ch = (wchar_t)(idx == 95 ? 0xB0 : glyphCode(idx));  // (127: the degree sign, as in the HUD font)
        TextOutW(dc, cx, cy + (fontCellH - tm.tmHeight) / 2, &ch, 1);
    }
    GdiFlush();
    std::vector<uint8_t> px(atlasW * atlasH * 4);
    const uint8_t* src = (const uint8_t*)bits;
    for (int i = 0; i < atlasW * atlasH; i++) {
        px[i * 4 + 0] = px[i * 4 + 1] = px[i * 4 + 2] = 255;
        px[i * 4 + 3] = src[i * 4 + 1];
    }
    for (int y = 0; y < HUDFONT_H; y++)  // the HUD font (proportional: ui.cpp reads HUDFONT_ADV)
        for (int x = 0; x < HUDFONT_W; x++) px[((hudFontY + y) * atlasW + x) * 4 + 3] = HUDFONT_ALPHA[y * HUDFONT_W + x];
    for (int y = atlasH - 4; y < atlasH; y++)
        for (int x = atlasW - 4; x < atlasW; x++) px[(y * atlasW + x) * 4 + 3] = 255;  // solid white block
    SelectObject(dc, oldF);
    SelectObject(dc, oldB);
    DeleteObject(font);
    DeleteObject(bmp);
    DeleteDC(dc);

    GpuBuf staging = makeBuffer(px.size(), VK_BUFFER_USAGE_TRANSFER_SRC_BIT, false);
    memcpy(staging.map, px.data(), px.size());
    VkImageCreateInfo ici{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    ici.imageType = VK_IMAGE_TYPE_2D;
    ici.format = VK_FORMAT_R8G8B8A8_UNORM;
    ici.extent = {(uint32_t)atlasW, (uint32_t)atlasH, 1};
    ici.mipLevels = 1;
    ici.arrayLayers = 1;
    ici.samples = VK_SAMPLE_COUNT_1_BIT;
    ici.tiling = VK_IMAGE_TILING_OPTIMAL;
    ici.usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
    VK(vkCreateImage(device, &ici, nullptr, &fontImg));
    VkMemoryRequirements req;
    vkGetImageMemoryRequirements(device, fontImg, &req);
    VkMemoryAllocateInfo mai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
    mai.allocationSize = req.size;
    mai.memoryTypeIndex = memType(req.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, 0);
    VK(vkAllocateMemory(device, &mai, nullptr, &fontMem));
    VK(vkBindImageMemory(device, fontImg, fontMem, 0));

    VkCommandBufferAllocateInfo cai{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
    cai.commandPool = pool;
    cai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    cai.commandBufferCount = 1;
    VkCommandBuffer cmd;
    VK(vkAllocateCommandBuffers(device, &cai, &cmd));
    VkCommandBufferBeginInfo cbi{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    cbi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    vkBeginCommandBuffer(cmd, &cbi);
    VkImageMemoryBarrier bar{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
    bar.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    bar.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    bar.srcQueueFamilyIndex = bar.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    bar.image = fontImg;
    bar.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    bar.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0, nullptr, 1, &bar);
    VkBufferImageCopy reg{};
    reg.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
    reg.imageExtent = {(uint32_t)atlasW, (uint32_t)atlasH, 1};
    vkCmdCopyBufferToImage(cmd, staging.buf, fontImg, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &reg);
    bar.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    bar.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    bar.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    bar.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 0, nullptr, 0, nullptr, 1, &bar);
    vkEndCommandBuffer(cmd);
    VkSubmitInfo si{VK_STRUCTURE_TYPE_SUBMIT_INFO};
    si.commandBufferCount = 1;
    si.pCommandBuffers = &cmd;
    VK(vkQueueSubmit(queue, 1, &si, VK_NULL_HANDLE));
    vkQueueWaitIdle(queue);
    vkFreeCommandBuffers(device, pool, 1, &cmd);
    freeBuf(device, staging);

    VkImageViewCreateInfo vci{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
    vci.image = fontImg;
    vci.viewType = VK_IMAGE_VIEW_TYPE_2D;
    vci.format = VK_FORMAT_R8G8B8A8_UNORM;
    vci.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    VK(vkCreateImageView(device, &vci, nullptr, &fontView));
    VkSamplerCreateInfo sci{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
    sci.magFilter = sci.minFilter = VK_FILTER_LINEAR;
    sci.addressModeU = sci.addressModeV = sci.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    VK(vkCreateSampler(device, &sci, nullptr, &sampler));
}

// ---------- procedural meshes ----------
struct MeshBuilder {
    std::vector<Vertex> v;
    std::vector<uint32_t> i;
    uint32_t base = 0;
    void begin() { base = (uint32_t)v.size(); }
    uint32_t add(v3 p, v3 n, v3 c = {1, 1, 1}) {
        v.push_back({p.x, p.y, p.z, n.x, n.y, n.z, c.x, c.y, c.z});
        return (uint32_t)v.size() - 1 - base;
    }
    void tri(uint32_t a, uint32_t b, uint32_t c) { i.insert(i.end(), {a, b, c}); }
    void flatTri(v3 a, v3 b, v3 c) {
        v3 n = norm(cross(b - a, c - a));
        uint32_t ia = add(a, n), ib = add(b, n), ic = add(c, n);
        tri(ia, ib, ic);
    }
};

void Renderer::createMeshes() {
    MeshBuilder mb;
    auto finish = [&](MeshId id, uint32_t firstIndex) {
        meshes[id] = {firstIndex, (uint32_t)mb.i.size() - firstIndex, (int32_t)mb.base};
    };
    // Sphere
    {
        uint32_t fi = (uint32_t)mb.i.size();
        mb.begin();
        const int LA = 16, LO = 28;
        for (int y = 0; y <= LA; y++)
            for (int x = 0; x <= LO; x++) {
                float th = PI * y / LA, ph = 2 * PI * x / LO;
                v3 p{std::sin(th) * std::cos(ph), std::cos(th), std::sin(th) * std::sin(ph)};
                mb.add(p, p);
            }
        for (int y = 0; y < LA; y++)
            for (int x = 0; x < LO; x++) {
                uint32_t a = y * (LO + 1) + x, b = a + 1, c = a + LO + 1, d = c + 1;
                mb.tri(a, c, b);
                mb.tri(b, c, d);
            }
        finish(MESH_SPHERE, fi);
    }
    // Cube (-1..1)
    {
        uint32_t fi = (uint32_t)mb.i.size();
        mb.begin();
        v3 n[6] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
        for (auto& f : n) {
            v3 u = std::fabs(f.y) > 0.5f ? v3{1, 0, 0} : v3{0, 1, 0};
            v3 w = cross(f, u);
            uint32_t a = mb.add(f - u - w, f), b = mb.add(f + u - w, f), c = mb.add(f + u + w, f), d = mb.add(f - u + w, f);
            mb.tri(a, b, c);
            mb.tri(a, c, d);
        }
        finish(MESH_CUBE, fi);
    }
    // Cylinder (radius 1, y 0..1)
    {
        uint32_t fi = (uint32_t)mb.i.size();
        mb.begin();
        const int S = 20;
        for (int k = 0; k <= S; k++) {
            float a = 2 * PI * k / S;
            v3 n{std::cos(a), 0, std::sin(a)};
            mb.add(n, n);
            mb.add(n + v3{0, 1, 0}, n);
        }
        for (int k = 0; k < S; k++) {
            uint32_t a = k * 2, b = a + 1, c = a + 2, d = a + 3;
            mb.tri(a, b, c);
            mb.tri(c, b, d);
        }
        for (int cap = 0; cap < 2; cap++) {
            float y = (float)cap;
            v3 n{0, cap ? 1.f : -1.f, 0};
            uint32_t ctr = mb.add({0, y, 0}, n);
            for (int k = 0; k <= S; k++) {
                float a = 2 * PI * k / S;
                mb.add({std::cos(a), y, std::sin(a)}, n);
            }
            for (int k = 0; k < S; k++) mb.tri(ctr, ctr + 1 + k, ctr + 2 + k);
        }
        finish(MESH_CYL, fi);
    }
    // Cone (radius 1 base at y=0, apex y=1)
    {
        uint32_t fi = (uint32_t)mb.i.size();
        mb.begin();
        const int S = 20;
        for (int k = 0; k < S; k++) {
            float a0 = 2 * PI * k / S, a1 = 2 * PI * (k + 1) / S, am = (a0 + a1) * 0.5f;
            v3 n0 = norm({std::cos(a0), 0.707f, std::sin(a0)}), n1 = norm({std::cos(a1), 0.707f, std::sin(a1)}), nm = norm({std::cos(am), 0.707f, std::sin(am)});
            uint32_t a = mb.add({std::cos(a0), 0, std::sin(a0)}, n0), b = mb.add({std::cos(a1), 0, std::sin(a1)}, n1), c = mb.add({0, 1, 0}, nm);
            mb.tri(a, c, b);
            uint32_t d = mb.add({0, 0, 0}, {0, -1, 0}), e = mb.add({std::cos(a0), 0, std::sin(a0)}, {0, -1, 0}), f = mb.add({std::cos(a1), 0, std::sin(a1)}, {0, -1, 0});
            mb.tri(d, e, f);
        }
        finish(MESH_CONE, fi);
    }
    // Octahedron (flat shaded)
    {
        uint32_t fi = (uint32_t)mb.i.size();
        mb.begin();
        v3 P[6] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
        int F[8][3] = {{0, 2, 4}, {4, 2, 1}, {1, 2, 5}, {5, 2, 0}, {4, 3, 0}, {1, 3, 4}, {5, 3, 1}, {0, 3, 5}};
        for (auto& f : F) mb.flatTri(P[f[0]], P[f[1]], P[f[2]]);
        finish(MESH_OCTA, fi);
    }
    // Torus (major 1, minor 0.25, XZ plane)
    {
        uint32_t fi = (uint32_t)mb.i.size();
        mb.begin();
        const int A = 28, B = 12;
        for (int a = 0; a <= A; a++)
            for (int b = 0; b <= B; b++) {
                float u = 2 * PI * a / A, w = 2 * PI * b / B;
                v3 c{std::cos(u), 0, std::sin(u)};
                v3 n = c * std::cos(w) + v3{0, std::sin(w), 0};
                mb.add(c + n * 0.25f, n);
            }
        for (int a = 0; a < A; a++)
            for (int b = 0; b < B; b++) {
                uint32_t p0 = a * (B + 1) + b, p1 = p0 + 1, p2 = p0 + B + 1, p3 = p2 + 1;
                mb.tri(p0, p2, p1);
                mb.tri(p1, p2, p3);
            }
        finish(MESH_TORUS, fi);
    }
    // Rock: lumpy faceted sphere
    {
        uint32_t fi = (uint32_t)mb.i.size();
        mb.begin();
        const int LA = 6, LO = 9;
        std::vector<v3> P;
        Rng r(1234);
        for (int y = 0; y <= LA; y++)
            for (int x = 0; x <= LO; x++) {
                float th = PI * y / LA, ph = 2 * PI * (x % LO) / LO;
                v3 p{std::sin(th) * std::cos(ph), std::cos(th), std::sin(th) * std::sin(ph)};
                P.push_back(p);
            }
        std::vector<float> rad(P.size());
        for (int y = 0; y <= LA; y++)
            for (int x = 0; x <= LO; x++) {
                int idx = y * (LO + 1) + x;
                if (x == LO) rad[idx] = rad[y * (LO + 1)];
                else if (y == 0 || y == LA) rad[idx] = y == 0 ? 0.85f : 0.9f;
                else rad[idx] = r.range(0.75f, 1.15f);
            }
        for (int y = 0; y < LA; y++)
            for (int x = 0; x < LO; x++) {
                int a = y * (LO + 1) + x, b = a + 1, c = a + LO + 1, d = c + 1;
                v3 pa = P[a] * rad[a], pb = P[b] * rad[b], pc = P[c] * rad[c], pd = P[d] * rad[d];
                mb.flatTri(pa, pb, pc);  // outward-facing winding
                mb.flatTri(pb, pd, pc);
            }
        finish(MESH_ROCK, fi);
    }
    // Quad (XZ, -1..1)
    {
        uint32_t fi = (uint32_t)mb.i.size();
        mb.begin();
        v3 n{0, 1, 0};
        uint32_t a = mb.add({-1, 0, -1}, n), b = mb.add({1, 0, -1}, n), c = mb.add({1, 0, 1}, n), d = mb.add({-1, 0, 1}, n);
        mb.tri(a, b, c);
        mb.tri(a, c, d);
        finish(MESH_QUAD, fi);
    }
    meshVB = makeBuffer(mb.v.size() * sizeof(Vertex), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, true);
    memcpy(meshVB.map, mb.v.data(), mb.v.size() * sizeof(Vertex));
    meshIB = makeBuffer(mb.i.size() * 4, VK_BUFFER_USAGE_INDEX_BUFFER_BIT, true);
    memcpy(meshIB.map, mb.i.data(), mb.i.size() * 4);
}

void Renderer::render(const FrameUBO& ubo, const std::vector<TDraw>& slots, const std::vector<TDraw>& cutSlots, const std::vector<TDraw>& lodSlots, const std::vector<TDraw>& shadowSlots, DrawLists& dl) {
    if (needResize || !swapchain) {
        needResize = false;
        recreateSwapchain();
    }
    if (!swapchain || !width || !height) { Sleep(10); return; }
    Frame& F = frames[cur];
    LARGE_INTEGER q0, q1, q2, qf; QueryPerformanceCounter(&q0); QueryPerformanceFrequency(&qf);
    vkWaitForFences(device, 1, &F.fence, VK_TRUE, UINT64_MAX);
    QueryPerformanceCounter(&q1);
    uint32_t img = 0;
    VkResult r = vkAcquireNextImageKHR(device, swapchain, UINT64_MAX, F.imgAvail, VK_NULL_HANDLE, &img);
    QueryPerformanceCounter(&q2);
    lastFenceMs = (q1.QuadPart - q0.QuadPart) * 1000.0 / qf.QuadPart;
    lastAcquireMs = (q2.QuadPart - q1.QuadPart) * 1000.0 / qf.QuadPart;
    if (r == VK_ERROR_OUT_OF_DATE_KHR) { needResize = true; return; }
    vkResetFences(device, 1, &F.fence);
    if (tsPool && tsUsed[cur]) {
        uint64_t t[TS];
        if (vkGetQueryPoolResults(device, tsPool, cur * TS, TS, sizeof t, t, sizeof(uint64_t), VK_QUERY_RESULT_64_BIT) == VK_SUCCESS)
            for (int i = 0; i < TS - 1; i++) gpuMs[i] = (double)(t[i + 1] - t[i]) * tsPeriod * 1e-6;
    }
    // Free terrain meshes the GPU can no longer be using.
    for (size_t i = 0; i < tdead.size();) {
        if (frameNo > tdead[i].second + FRAMES + 1) {
            freeTerrainRange(tmeshes[tdead[i].first]);
            tfree.push_back(tdead[i].first);
            tdead[i] = tdead.back();
            tdead.pop_back();
        } else i++;
    }

    memcpy(F.ubo.map, &ubo, sizeof ubo);
    Instance* ip = (Instance*)F.inst.map;
    uint32_t ic = 0;
    struct Range { uint32_t first, count; } ro[MESH_COUNT], rb[MESH_COUNT], rv[MESH_COUNT];
    auto pack = [&](std::vector<Instance>* lists, Range* rr) {
        for (int m = 0; m < MESH_COUNT; m++) {
            uint32_t n = std::min((uint32_t)lists[m].size(), MAX_INST - ic);
            rr[m] = {ic, n};
            if (n) memcpy(ip + ic, lists[m].data(), n * sizeof(Instance));
            ic += n;
        }
    };
    pack(dl.opaque, ro);
    pack(dl.blend, rb);
    pack(dl.view, rv);
    uint32_t hn = std::min((uint32_t)dl.hud.size(), MAX_HUD);
    if (hn && ubo.access.x > 0.5f)  // (the colour filter for the interface too)
        for (uint32_t i = 0; i < hn; i++) colourFilter(dl.hud[i].r, dl.hud[i].g, dl.hud[i].b, (int)(ubo.access.x + 0.5f), ubo.access.y);
    if (hn) memcpy(F.hud.map, dl.hud.data(), hn * sizeof(HudVert));

    VkCommandBuffer cmd = F.cmd;
    vkResetCommandBuffer(cmd, 0);
    VkCommandBufferBeginInfo bi{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    vkBeginCommandBuffer(cmd, &bi);
    auto stamp = [&](int i) { if (tsPool) vkCmdWriteTimestamp(cmd, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, tsPool, cur * TS + i); };
    if (tsPool) { vkCmdResetQueryPool(cmd, tsPool, cur * TS, TS); tsUsed[cur] = true; }
    stamp(0);
    // terrain uploads since the last frame: through this frame's staging buffer into video memory
    if (!pendCopies.empty()) {
        if (!F.stage.buf || F.stageSize < pendData.size()) {
            freeBuf(device, F.stage);
            F.stageSize = std::max<VkDeviceSize>(pendData.size(), (VkDeviceSize)16 << 20);
            F.stage = makeBuffer(F.stageSize, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, false);
        }
        memcpy(F.stage.map, pendData.data(), pendData.size());
        std::vector<VkBufferCopy> regs;
        for (size_t i = 0; i < pendCopies.size();) {
            int a = pendCopies[i].arena;
            regs.clear();
            for (; i < pendCopies.size() && pendCopies[i].arena == a; i++) regs.push_back({pendCopies[i].src, pendCopies[i].dst, pendCopies[i].size});
            vkCmdCopyBuffer(cmd, F.stage.buf, arenas[a].vb.buf, (uint32_t)regs.size(), regs.data());
        }
        VkMemoryBarrier mb{VK_STRUCTURE_TYPE_MEMORY_BARRIER};
        mb.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        mb.dstAccessMask = VK_ACCESS_VERTEX_ATTRIBUTE_READ_BIT;
        vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_VERTEX_INPUT_BIT, 0, 1, &mb, 0, nullptr, 0, nullptr);
        pendCopies.clear();
        pendData.clear();
        if (pendData.capacity() > (64u << 20)) std::vector<uint8_t>().swap(pendData);
    }
    // ---- half-resolution sky pass ----
    {
        VkRenderPassBeginInfo kbi{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
        kbi.renderPass = skyPass;
        kbi.framebuffer = skyFB;
        kbi.renderArea = {{0, 0}, {skyW, skyH}};
        vkCmdBeginRenderPass(cmd, &kbi, VK_SUBPASS_CONTENTS_INLINE);
        VkViewport kvp{0, 0, (float)skyW, (float)skyH, 0, 1};
        VkRect2D ksc{{0, 0}, {skyW, skyH}};
        vkCmdSetViewport(cmd, 0, 1, &kvp);
        vkCmdSetScissor(cmd, 0, 1, &ksc);
        vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, layout, 0, 1, &F.ds, 0, nullptr);
        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pSkyHalf);
        vkCmdDraw(cmd, 3, 1, 0, 0);
        vkCmdEndRenderPass(cmd);
    }
    stamp(1);
    // ---- shadow pass: depth from the sun/moon ----
    // Skipped entirely while shadows are off: clearing a 4096x4096 depth map every frame costs more than the
    // whole world. It runs once so the map is in its readable layout.
    static bool shadowInit = false;
    if (ubo.shadow.x > 0 || !shadowInit) {
        shadowInit = true;
        VkClearValue sc{};
        sc.depthStencil = {1.0f, 0};
        VkRenderPassBeginInfo sbi{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
        sbi.renderPass = shadowPass;
        sbi.framebuffer = shadowFB;
        sbi.renderArea = {{0, 0}, {SHADOW_RES, SHADOW_RES}};
        sbi.clearValueCount = 1;
        sbi.pClearValues = &sc;
        vkCmdBeginRenderPass(cmd, &sbi, VK_SUBPASS_CONTENTS_INLINE);
        if (ubo.shadow.x > 0) {
            VkViewport svp{0, 0, (float)SHADOW_RES, (float)SHADOW_RES, 0, 1};
            VkRect2D ssc{{0, 0}, {SHADOW_RES, SHADOW_RES}};
            vkCmdSetViewport(cmd, 0, 1, &svp);
            vkCmdSetScissor(cmd, 0, 1, &ssc);
            vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, layout, 0, 1, &F.ds, 0, nullptr);
            VkDeviceSize z0 = 0;
            vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pShadowT);
            (void)z0;
            drawTerrain(cmd, shadowSlots);
            VkBuffer svb[2] = {meshVB.buf, F.inst.buf};
            VkDeviceSize soff[2] = {0, 0};
            vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pShadowO);
            vkCmdBindVertexBuffers(cmd, 0, 2, svb, soff);
            vkCmdBindIndexBuffer(cmd, meshIB.buf, 0, VK_INDEX_TYPE_UINT32);
            for (int m = 0; m < MESH_COUNT; m++)
                if (ro[m].count && m != MESH_QUAD) vkCmdDrawIndexed(cmd, meshes[m].indexCount, ro[m].count, meshes[m].firstIndex, meshes[m].vertexOffset, ro[m].first);
        }
        vkCmdEndRenderPass(cmd);
    }
    VkClearValue cv[2]{};
    cv[0].color = {{0, 0, 0, 1}};
    cv[1].depthStencil = {1.0f, 0};
    VkRenderPassBeginInfo rbi{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
    rbi.renderPass = renderPass;
    rbi.framebuffer = framebuffers[img];
    rbi.renderArea = {{0, 0}, extent};
    rbi.clearValueCount = 2;
    rbi.pClearValues = cv;
    vkCmdBeginRenderPass(cmd, &rbi, VK_SUBPASS_CONTENTS_INLINE);
    VkViewport vp{0, 0, (float)extent.width, (float)extent.height, 0, 1};
    VkRect2D sc{{0, 0}, extent};
    vkCmdSetViewport(cmd, 0, 1, &vp);
    vkCmdSetScissor(cmd, 0, 1, &sc);
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, layout, 0, 1, &F.ds, 0, nullptr);

    VkDeviceSize zero = 0;
    // Sky over the whole screen, then the distant terrain with its own far projection, then a fresh depth
    // buffer for everything near (the distant rings have a hole wherever near terrain is drawn).
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pSkyFirst);
    vkCmdDraw(cmd, 3, 1, 0, 0);
    if (!lodSlots.empty()) {
        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pLod);
        drawTerrain(cmd, lodSlots);
        VkClearAttachment dca{};
        dca.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT;
        dca.clearValue.depthStencil = {1.0f, 0};
        VkClearRect dcr{sc, 0, 1};
        vkCmdClearAttachments(cmd, 1, &dca, 1, &dcr);
    }
    stamp(2);
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pTerrain);
    drawTerrain(cmd, slots);
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pTerrainCut);
    drawTerrain(cmd, cutSlots);
    stamp(3);

    VkBuffer vbs[2] = {meshVB.buf, F.inst.buf};
    VkDeviceSize offs[2] = {0, 0};
    auto drawLists = [&](Range* rr) {
        for (int m = 0; m < MESH_COUNT; m++)
            if (rr[m].count) vkCmdDrawIndexed(cmd, meshes[m].indexCount, rr[m].count, meshes[m].firstIndex, meshes[m].vertexOffset, rr[m].first);
    };
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pObj);
    vkCmdBindVertexBuffers(cmd, 0, 2, vbs, offs);
    vkCmdBindIndexBuffer(cmd, meshIB.buf, 0, VK_INDEX_TYPE_UINT32);
    drawLists(ro);
    stamp(4);
    stamp(5);
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pBlend);
    drawLists(rb);
    // Viewmodel: clear depth so the weapon never clips into the world.
    VkClearAttachment ca{};
    ca.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT;
    ca.clearValue.depthStencil = {1.0f, 0};
    VkClearRect cr{sc, 0, 1};
    vkCmdClearAttachments(cmd, 1, &ca, 1, &cr);
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pObj);
    drawLists(rv);

    stamp(6);
    if (hn) {
        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pHud);
        vkCmdBindVertexBuffers(cmd, 0, 1, &F.hud.buf, &zero);
        vkCmdDraw(cmd, hn, 1, 0, 0);
    }
    stamp(7);
    vkCmdEndRenderPass(cmd);
    GpuBuf shot;
    bool capturing = !capturePath.empty();
    if (capturing) {
        shot = makeBuffer((VkDeviceSize)extent.width * extent.height * 4, VK_BUFFER_USAGE_TRANSFER_DST_BIT, false);
        VkImageMemoryBarrier bar{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
        bar.oldLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
        bar.newLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
        bar.srcQueueFamilyIndex = bar.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        bar.image = images[img];
        bar.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
        bar.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
        bar.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
        vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0, nullptr, 1, &bar);
        VkBufferImageCopy reg{};
        reg.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
        reg.imageExtent = {extent.width, extent.height, 1};
        vkCmdCopyImageToBuffer(cmd, images[img], VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, shot.buf, 1, &reg);
        bar.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
        bar.newLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
        bar.srcAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
        bar.dstAccessMask = 0;
        vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, 0, 0, nullptr, 0, nullptr, 1, &bar);
    }
    vkEndCommandBuffer(cmd);

    VkPipelineStageFlags waitStage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    VkSubmitInfo si{VK_STRUCTURE_TYPE_SUBMIT_INFO};
    si.waitSemaphoreCount = 1;
    si.pWaitSemaphores = &F.imgAvail;
    si.pWaitDstStageMask = &waitStage;
    si.commandBufferCount = 1;
    si.pCommandBuffers = &cmd;
    si.signalSemaphoreCount = 1;
    si.pSignalSemaphores = &renderDone[img];
    VK(vkQueueSubmit(queue, 1, &si, F.fence));
    if (capturing) {
        vkQueueWaitIdle(queue);
        uint32_t w = extent.width, h = extent.height;
        FILE* f = fopen(capturePath.c_str(), "wb");
        if (f) {
            uint32_t rowBytes = w * 3, pad = (4 - rowBytes % 4) % 4, imgBytes = (rowBytes + pad) * h;
            uint8_t hdr[54] = {'B', 'M'};
            auto put32 = [&](int o, uint32_t v) { memcpy(hdr + o, &v, 4); };
            put32(2, 54 + imgBytes); put32(10, 54); put32(14, 40); put32(18, w); put32(22, h);
            hdr[26] = 1; hdr[28] = 24; put32(34, imgBytes);
            fwrite(hdr, 1, 54, f);
            const uint8_t* src = (const uint8_t*)shot.map;
            bool rgba = format == VK_FORMAT_R8G8B8A8_SRGB || format == VK_FORMAT_R8G8B8A8_UNORM;
            std::vector<uint8_t> row(rowBytes + pad, 0);
            for (int y = (int)h - 1; y >= 0; y--) {
                for (uint32_t x = 0; x < w; x++) {
                    const uint8_t* p = src + ((size_t)y * w + x) * 4;
                    row[x * 3 + 0] = rgba ? p[2] : p[0];
                    row[x * 3 + 1] = p[1];
                    row[x * 3 + 2] = rgba ? p[0] : p[2];
                }
                fwrite(row.data(), 1, row.size(), f);
            }
            fclose(f);
            logf("saved screenshot %s\n", capturePath.c_str());
        }
        freeBuf(device, shot);
        capturePath.clear();
    }
    VkPresentInfoKHR pi{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};
    pi.waitSemaphoreCount = 1;
    pi.pWaitSemaphores = &renderDone[img];
    pi.swapchainCount = 1;
    pi.pSwapchains = &swapchain;
    pi.pImageIndices = &img;
    r = vkQueuePresentKHR(queue, &pi);
    if (r == VK_ERROR_OUT_OF_DATE_KHR || r == VK_SUBOPTIMAL_KHR) needResize = true;
    cur = (cur + 1) % FRAMES;
    frameNo++;
}

void Renderer::shutdown() {
    if (!device) return;
    vkDeviceWaitIdle(device);
    if (tsPool) vkDestroyQueryPool(device, tsPool, nullptr);
    for (auto& F : frames) {
        freeBuf(device, F.ubo);
        freeBuf(device, F.inst);
        freeBuf(device, F.hud);
        vkDestroySemaphore(device, F.imgAvail, nullptr);
        vkDestroyFence(device, F.fence, nullptr);
    }
    vkDestroyPipeline(device, pSkyHalf, nullptr);
    vkDestroyRenderPass(device, skyPass, nullptr);
    vkDestroyPipeline(device, pShadowT, nullptr);
    vkDestroyPipeline(device, pShadowO, nullptr);
    vkDestroyFramebuffer(device, shadowFB, nullptr);
    vkDestroyRenderPass(device, shadowPass, nullptr);
    vkDestroySampler(device, shadowSampler, nullptr);
    vkDestroyImageView(device, shadowView, nullptr);
    vkDestroyImage(device, shadowImg, nullptr);
    vkFreeMemory(device, shadowMem, nullptr);
    for (auto& a : arenas) freeBuf(device, a.vb);
    arenas.clear();
    for (auto& F : frames) freeBuf(device, F.stage);
    freeBuf(device, quadIB);
    freeBuf(device, meshVB);
    freeBuf(device, meshIB);
    vkDestroySampler(device, sampler, nullptr);
    vkDestroySampler(device, atlasSampler, nullptr);
    vkDestroyImageView(device, atlasView, nullptr);
    vkDestroyImage(device, atlasImg, nullptr);
    vkFreeMemory(device, atlasMem, nullptr);
    vkDestroyImageView(device, fontView, nullptr);
    vkDestroyImage(device, fontImg, nullptr);
    vkFreeMemory(device, fontMem, nullptr);
    vkDestroyDescriptorPool(device, dpool, nullptr);
    vkDestroyCommandPool(device, pool, nullptr);
    for (VkPipeline p : {pTerrain, pTerrainCut, pLod, pSkyFirst, pObj, pBlend, pSky, pHud}) vkDestroyPipeline(device, p, nullptr);
    vkDestroyPipelineLayout(device, layout, nullptr);
    vkDestroyDescriptorSetLayout(device, dsl, nullptr);
    destroySwapchain();
    vkDestroyRenderPass(device, renderPass, nullptr);
    vkDestroyDevice(device, nullptr);
    vkDestroySurfaceKHR(instance, surface, nullptr);
    if (messenger) {
        auto fn = (PFN_vkDestroyDebugUtilsMessengerEXT)vkGetInstanceProcAddr(instance, "vkDestroyDebugUtilsMessengerEXT");
        if (fn) fn(instance, messenger, nullptr);
    }
    vkDestroyInstance(instance, nullptr);
    device = VK_NULL_HANDLE;
}

// ---------------- shadow map ----------------
void Renderer::createShadow() {
    VkImageCreateInfo ici{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    ici.imageType = VK_IMAGE_TYPE_2D;
    ici.format = VK_FORMAT_D32_SFLOAT;
    ici.extent = {SHADOW_RES, SHADOW_RES, 1};
    ici.mipLevels = 1;
    ici.arrayLayers = 1;
    ici.samples = VK_SAMPLE_COUNT_1_BIT;
    ici.tiling = VK_IMAGE_TILING_OPTIMAL;
    ici.usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
    VK(vkCreateImage(device, &ici, nullptr, &shadowImg));
    VkMemoryRequirements req;
    vkGetImageMemoryRequirements(device, shadowImg, &req);
    VkMemoryAllocateInfo mai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
    mai.allocationSize = req.size;
    mai.memoryTypeIndex = memType(req.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, 0);
    VK(vkAllocateMemory(device, &mai, nullptr, &shadowMem));
    VK(vkBindImageMemory(device, shadowImg, shadowMem, 0));
    VkImageViewCreateInfo vci{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
    vci.image = shadowImg;
    vci.viewType = VK_IMAGE_VIEW_TYPE_2D;
    vci.format = VK_FORMAT_D32_SFLOAT;
    vci.subresourceRange = {VK_IMAGE_ASPECT_DEPTH_BIT, 0, 1, 0, 1};
    VK(vkCreateImageView(device, &vci, nullptr, &shadowView));
    VkSamplerCreateInfo sci{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
    sci.magFilter = sci.minFilter = VK_FILTER_LINEAR;
    sci.addressModeU = sci.addressModeV = sci.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER;
    sci.borderColor = VK_BORDER_COLOR_FLOAT_OPAQUE_WHITE;
    sci.compareEnable = VK_TRUE;
    sci.compareOp = VK_COMPARE_OP_LESS_OR_EQUAL;
    VK(vkCreateSampler(device, &sci, nullptr, &shadowSampler));

    VkAttachmentDescription att{};
    att.format = VK_FORMAT_D32_SFLOAT;
    att.samples = VK_SAMPLE_COUNT_1_BIT;
    att.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    att.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    att.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    att.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    att.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    att.finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL;
    VkAttachmentReference dref{0, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL};
    VkSubpassDescription sub{};
    sub.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    sub.pDepthStencilAttachment = &dref;
    VkSubpassDependency dep[2]{};
    dep[0].srcSubpass = VK_SUBPASS_EXTERNAL;
    dep[0].dstSubpass = 0;
    dep[0].srcStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
    dep[0].dstStageMask = VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
    dep[0].srcAccessMask = VK_ACCESS_SHADER_READ_BIT;
    dep[0].dstAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
    dep[1].srcSubpass = 0;
    dep[1].dstSubpass = VK_SUBPASS_EXTERNAL;
    dep[1].srcStageMask = VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
    dep[1].dstStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
    dep[1].srcAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
    dep[1].dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
    VkRenderPassCreateInfo rpci{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO};
    rpci.attachmentCount = 1;
    rpci.pAttachments = &att;
    rpci.subpassCount = 1;
    rpci.pSubpasses = &sub;
    rpci.dependencyCount = 2;
    rpci.pDependencies = dep;
    VK(vkCreateRenderPass(device, &rpci, nullptr, &shadowPass));
    VkFramebufferCreateInfo fci{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};
    fci.renderPass = shadowPass;
    fci.attachmentCount = 1;
    fci.pAttachments = &shadowView;
    fci.width = fci.height = SHADOW_RES;
    fci.layers = 1;
    VK(vkCreateFramebuffer(device, &fci, nullptr, &shadowFB));
}

VkPipeline Renderer::makeShadowPipeline(const char* vsName, int kind) {
    VkShaderModule vs = loadShader(vsName);
    VkPipelineShaderStageCreateInfo st{VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO};
    st.stage = VK_SHADER_STAGE_VERTEX_BIT;
    st.module = vs;
    st.pName = "main";
    std::vector<VkVertexInputBindingDescription> binds;
    std::vector<VkVertexInputAttributeDescription> attrs;
    binds.push_back({0, kind == 0 ? (uint32_t)sizeof(TVertex) : (uint32_t)sizeof(Vertex), VK_VERTEX_INPUT_RATE_VERTEX});
    attrs.push_back({0, 0, VK_FORMAT_R32G32B32_SFLOAT, 0});
    if (kind == 1) {
        binds.push_back({1, sizeof(Instance), VK_VERTEX_INPUT_RATE_INSTANCE});
        for (uint32_t i = 0; i < 4; i++) attrs.push_back({3 + i, 1, VK_FORMAT_R32G32B32A32_SFLOAT, i * 16});
    }
    VkPipelineVertexInputStateCreateInfo vi{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    vi.vertexBindingDescriptionCount = (uint32_t)binds.size();
    vi.pVertexBindingDescriptions = binds.data();
    vi.vertexAttributeDescriptionCount = (uint32_t)attrs.size();
    vi.pVertexAttributeDescriptions = attrs.data();
    VkPipelineInputAssemblyStateCreateInfo ia{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
    ia.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    VkPipelineViewportStateCreateInfo vp{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
    vp.viewportCount = 1;
    vp.scissorCount = 1;
    VkPipelineRasterizationStateCreateInfo rs{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
    rs.polygonMode = VK_POLYGON_MODE_FILL;
    rs.cullMode = VK_CULL_MODE_NONE;
    rs.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
    rs.lineWidth = 1.0f;
    rs.depthBiasEnable = VK_TRUE;
    rs.depthBiasConstantFactor = 1.25f;
    rs.depthBiasSlopeFactor = 1.75f;
    VkPipelineMultisampleStateCreateInfo ms{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
    ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
    VkPipelineDepthStencilStateCreateInfo ds{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};
    ds.depthTestEnable = VK_TRUE;
    ds.depthWriteEnable = VK_TRUE;
    ds.depthCompareOp = VK_COMPARE_OP_LESS_OR_EQUAL;
    VkPipelineColorBlendStateCreateInfo cbs{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
    VkDynamicState dyn[2] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
    VkPipelineDynamicStateCreateInfo dys{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
    dys.dynamicStateCount = 2;
    dys.pDynamicStates = dyn;
    VkGraphicsPipelineCreateInfo ci{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
    ci.stageCount = 1;
    ci.pStages = &st;
    ci.pVertexInputState = &vi;
    ci.pInputAssemblyState = &ia;
    ci.pViewportState = &vp;
    ci.pRasterizationState = &rs;
    ci.pMultisampleState = &ms;
    ci.pDepthStencilState = &ds;
    ci.pColorBlendState = &cbs;
    ci.pDynamicState = &dys;
    ci.layout = layout;
    ci.renderPass = shadowPass;
    VkPipeline p;
    VK(vkCreateGraphicsPipelines(device, VK_NULL_HANDLE, 1, &ci, nullptr, &p));
    vkDestroyShaderModule(device, vs, nullptr);
    return p;
}

// ---------------- half-resolution sky target ----------------
void Renderer::createSkyTarget() {
    if (!skyPass) {
        VkAttachmentDescription att{};
        att.format = VK_FORMAT_R16G16B16A16_SFLOAT;
        att.samples = VK_SAMPLE_COUNT_1_BIT;
        att.loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
        att.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        att.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
        att.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        att.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        att.finalLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        VkAttachmentReference cref{0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
        VkSubpassDescription sub{};
        sub.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
        sub.colorAttachmentCount = 1;
        sub.pColorAttachments = &cref;
        VkSubpassDependency dep[2]{};
        dep[0].srcSubpass = VK_SUBPASS_EXTERNAL;
        dep[0].dstSubpass = 0;
        dep[0].srcStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
        dep[0].dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
        dep[0].srcAccessMask = VK_ACCESS_SHADER_READ_BIT;
        dep[0].dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
        dep[1].srcSubpass = 0;
        dep[1].dstSubpass = VK_SUBPASS_EXTERNAL;
        dep[1].srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
        dep[1].dstStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
        dep[1].srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
        dep[1].dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
        VkRenderPassCreateInfo rpci{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO};
        rpci.attachmentCount = 1;
        rpci.pAttachments = &att;
        rpci.subpassCount = 1;
        rpci.pSubpasses = &sub;
        rpci.dependencyCount = 2;
        rpci.pDependencies = dep;
        VK(vkCreateRenderPass(device, &rpci, nullptr, &skyPass));
    }
    skyW = std::max(1u, extent.width / 2);
    skyH = std::max(1u, extent.height / 2);
    VkImageCreateInfo ici{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    ici.imageType = VK_IMAGE_TYPE_2D;
    ici.format = VK_FORMAT_R16G16B16A16_SFLOAT;
    ici.extent = {skyW, skyH, 1};
    ici.mipLevels = 1;
    ici.arrayLayers = 1;
    ici.samples = VK_SAMPLE_COUNT_1_BIT;
    ici.tiling = VK_IMAGE_TILING_OPTIMAL;
    ici.usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
    VK(vkCreateImage(device, &ici, nullptr, &skyImg));
    VkMemoryRequirements req;
    vkGetImageMemoryRequirements(device, skyImg, &req);
    VkMemoryAllocateInfo mai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
    mai.allocationSize = req.size;
    mai.memoryTypeIndex = memType(req.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, 0);
    VK(vkAllocateMemory(device, &mai, nullptr, &skyMem));
    VK(vkBindImageMemory(device, skyImg, skyMem, 0));
    VkImageViewCreateInfo vci{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
    vci.image = skyImg;
    vci.viewType = VK_IMAGE_VIEW_TYPE_2D;
    vci.format = VK_FORMAT_R16G16B16A16_SFLOAT;
    vci.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    VK(vkCreateImageView(device, &vci, nullptr, &skyView));
    VkFramebufferCreateInfo fci{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};
    fci.renderPass = skyPass;
    fci.attachmentCount = 1;
    fci.pAttachments = &skyView;
    fci.width = skyW;
    fci.height = skyH;
    fci.layers = 1;
    VK(vkCreateFramebuffer(device, &fci, nullptr, &skyFB));
}

void Renderer::destroySkyTarget() {
    if (skyFB) vkDestroyFramebuffer(device, skyFB, nullptr);
    if (skyView) vkDestroyImageView(device, skyView, nullptr);
    if (skyImg) vkDestroyImage(device, skyImg, nullptr);
    if (skyMem) vkFreeMemory(device, skyMem, nullptr);
    skyFB = VK_NULL_HANDLE;
    skyView = VK_NULL_HANDLE;
    skyImg = VK_NULL_HANDLE;
    skyMem = VK_NULL_HANDLE;
}

void Renderer::bindSkyDescriptor() {
    if (!skyView) return;
    for (auto& F : frames) {
        if (!F.ds) continue;
        VkDescriptorImageInfo kii{sampler, skyView, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
        VkWriteDescriptorSet w{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
        w.dstSet = F.ds;
        w.dstBinding = 3;
        w.descriptorCount = 1;
        w.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        w.pImageInfo = &kii;
        vkUpdateDescriptorSets(device, 1, &w, 0, nullptr);
    }
}

// ---------------- terrain meshes ----------------
int Renderer::uploadTerrain(const TVertex* v, uint32_t vertCount) {
    uint32_t quads = std::min(vertCount / 4, MAX_TERRAIN_QUADS);
    if (!quads) return -1;
    // first fit in an arena with room; a new arena when none has
    int ai = -1;
    uint32_t first = 0;
    for (int a = 0; a < (int)arenas.size() && ai < 0; a++)
        for (auto it = arenas[a].freeQ.begin(); it != arenas[a].freeQ.end(); ++it)
            if (it->second >= quads) {
                ai = a; first = it->first;
                uint32_t rest = it->second - quads;
                arenas[a].freeQ.erase(it);
                if (rest) arenas[a].freeQ[first + quads] = rest;
                break;
            }
    if (ai < 0) {
        Arena A;
        // in video memory: the GPU reads terrain every frame, far faster than over the bus from system memory
        A.vb = makeDeviceBuffer((VkDeviceSize)ARENA_QUADS * 4 * sizeof(TVertex), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT);
        A.freeQ[quads] = ARENA_QUADS - quads;
        arenas.push_back(std::move(A));
        logf("terrain arena %d (%d MB total)\n", (int)arenas.size(), (int)(arenas.size() * ARENA_QUADS * 4 * sizeof(TVertex) >> 20));
        ai = (int)arenas.size() - 1; first = 0;
    }
    int id;
    if (!tfree.empty()) { id = tfree.back(); tfree.pop_back(); }
    else { id = (int)tmeshes.size(); tmeshes.push_back({}); }
    TMesh& t = tmeshes[id];
    VkDeviceSize bytes = (VkDeviceSize)quads * 4 * sizeof(TVertex);
    pendCopies.push_back({ai, (VkDeviceSize)pendData.size(), (VkDeviceSize)first * 4 * sizeof(TVertex), bytes});
    pendData.insert(pendData.end(), (const uint8_t*)v, (const uint8_t*)v + bytes);
    t.arena = ai; t.first = first; t.quads = quads;
    t.live = true;
    return id;
}
void Renderer::releaseTerrain(int id) {
    if (id < 0 || id >= (int)tmeshes.size() || !tmeshes[id].live) return;
    tmeshes[id].live = false;
    tdead.push_back({id, frameNo});
}
void Renderer::freeTerrainRange(TMesh& t) {
    if (t.arena < 0) return;
    auto& F = arenas[t.arena].freeQ;
    uint32_t a = t.first, n = t.quads;
    auto nx = F.lower_bound(a);
    if (nx != F.end() && nx->first == a + n) { n += nx->second; nx = F.erase(nx); }  // merge with the next range
    if (nx != F.begin()) {
        auto pv = std::prev(nx);
        if (pv->first + pv->second == a) { pv->second += n; t = TMesh{}; return; }  // and the previous
    }
    F[a] = n;
    t = TMesh{};
}
void Renderer::drawTerrain(VkCommandBuffer cmd, const std::vector<TDraw>& draws) {
    vkCmdBindIndexBuffer(cmd, quadIB.buf, 0, VK_INDEX_TYPE_UINT32);
    VkDeviceSize zero = 0;
    int bound = -1;
    float placed[3] = {NAN, NAN, NAN};
    for (const TDraw& d : draws) {
        if (d.mesh < 0 || d.mesh >= (int)tmeshes.size()) continue;
        TMesh& t = tmeshes[d.mesh];
        if (t.arena < 0 || d.first >= t.quads) continue;
        uint32_t n = std::min(d.quads, t.quads - d.first);
        if (!n) continue;
        if (t.arena != bound) { vkCmdBindVertexBuffers(cmd, 0, 1, &arenas[t.arena].vb.buf, &zero); bound = t.arena; }
        if (d.ox != placed[0] || d.oy != placed[1] || d.oz != placed[2]) {
            float pc[4] = {d.ox, d.oy, d.oz, 0};
            vkCmdPushConstants(cmd, layout, VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof pc, pc);
            placed[0] = d.ox; placed[1] = d.oy; placed[2] = d.oz;
        }
        vkCmdDrawIndexed(cmd, n * 6, 1, 0, (int32_t)((t.first + d.first) * 4), 0);
    }
}

// ---------------- block texture atlas: painted on the CPU (textures.cpp), uploaded once ----------------
// The block textures go to the GPU as an array of layers (one a tile, 256 to 2048) of 16x16 texels with a full mip chain, so each
// texture repeats on its own (merged faces span several blocks) and distant faces sample smaller copies
// instead of shimmering, with no bleeding between neighbouring textures.
static float srgbToLin(float c) { return c <= 0.04045f ? c / 12.92f : std::pow((c + 0.055f) / 1.055f, 2.4f); }
static float linToSrgb(float c) { return c <= 0.0031308f ? c * 12.92f : 1.055f * std::pow(c, 1 / 2.4f) - 0.055f; }
void Renderer::createAtlas() {
    const int A = 256, T = 16, MIPS = 5;  // rows of 16 tiles of 16x16 texels; mips 16, 8, 4, 2, 1
    const int ROWS = atlasRows();  // (taller than ATLAS_H once the content tiles are in: atlas.cpp)
    int LAYERS = ROWS;  // (16 tiles a row of 16 pixels)
    {
        VkPhysicalDeviceProperties pr;
        vkGetPhysicalDeviceProperties(phys, &pr);
        if ((uint32_t)LAYERS > pr.limits.maxImageArrayLayers) { logf("GPU allows %u texture layers of %d; tiles past it go blank\n", pr.limits.maxImageArrayLayers, LAYERS); LAYERS = (int)pr.limits.maxImageArrayLayers; }
    }
    std::vector<uint8_t> px((size_t)A * ROWS * 4, 128);
    paintBlockAtlas(px);  // textures.cpp
    blockPx = px;
    // The GPU copy holds the true sRGB colours (the painted atlas is halved) in an sRGB image, so sampling
    // returns linear colour for free.
    for (size_t i = 0; i < px.size(); i++) if ((i & 3) != 3) px[i] = (uint8_t)std::min(255, px[i] * 2);
    // layer-major texels for every mip level, built by averaging in linear light (colour weighted by alpha)
    std::vector<uint8_t> all;
    std::vector<VkBufferImageCopy> regs;
    std::vector<float> lin((size_t)LAYERS * T * T * 4), next;
    for (int l = 0; l < LAYERS; l++)
        for (int y = 0; y < T; y++)
            for (int x = 0; x < T; x++) {
                const uint8_t* p = &px[(size_t)(((l / 16) * T + y) * A + (l % 16) * T + x) * 4];
                float* q = &lin[(((size_t)l * T + y) * T + x) * 4];
                for (int c = 0; c < 3; c++) q[c] = srgbToLin(p[c] / 255.0f);
                q[3] = p[3] / 255.0f;
            }
    int sz = T;
    for (int m = 0; m < MIPS; m++) {
        if (m > 0) {
            int ns = sz / 2;
            next.assign((size_t)LAYERS * ns * ns * 4, 0);
            for (int l = 0; l < LAYERS; l++)
                for (int y = 0; y < ns; y++)
                    for (int x = 0; x < ns; x++) {
                        float acc[4] = {}, w = 0;
                        for (int k = 0; k < 4; k++) {
                            const float* q = &lin[(((size_t)l * sz + y * 2 + k / 2) * sz + x * 2 + k % 2) * 4];
                            for (int c = 0; c < 3; c++) acc[c] += q[c] * q[3];
                            acc[3] += q[3]; w += q[3];
                        }
                        float* o = &next[(((size_t)l * ns + y) * ns + x) * 4];
                        for (int c = 0; c < 3; c++) o[c] = w > 0 ? acc[c] / w : 0;
                        o[3] = std::min(1.0f, acc[3] / 4 * 1.25f);  // keeps cut-out plants from thinning away at a distance
                    }
            lin.swap(next);
            sz = ns;
        }
        VkBufferImageCopy reg{};
        reg.bufferOffset = all.size();
        reg.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, (uint32_t)m, 0, (uint32_t)LAYERS};
        reg.imageExtent = {(uint32_t)sz, (uint32_t)sz, 1};
        regs.push_back(reg);
        for (size_t i = 0; i < lin.size(); i++) {
            float v = (i & 3) == 3 ? lin[i] : linToSrgb(lin[i]);
            all.push_back((uint8_t)std::min(255.0f, std::max(0.0f, v * 255.0f + 0.5f)));
        }
    }
    GpuBuf staging = makeBuffer(all.size(), VK_BUFFER_USAGE_TRANSFER_SRC_BIT, false);
    memcpy(staging.map, all.data(), all.size());
    VkImageCreateInfo ici{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    ici.imageType = VK_IMAGE_TYPE_2D;
    ici.format = VK_FORMAT_R8G8B8A8_SRGB;
    ici.extent = {(uint32_t)T, (uint32_t)T, 1};
    ici.mipLevels = MIPS;
    ici.arrayLayers = LAYERS;
    ici.samples = VK_SAMPLE_COUNT_1_BIT;
    ici.tiling = VK_IMAGE_TILING_OPTIMAL;
    ici.usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
    VK(vkCreateImage(device, &ici, nullptr, &atlasImg));
    VkMemoryRequirements req;
    vkGetImageMemoryRequirements(device, atlasImg, &req);
    VkMemoryAllocateInfo mai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
    mai.allocationSize = req.size;
    mai.memoryTypeIndex = memType(req.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, 0);
    VK(vkAllocateMemory(device, &mai, nullptr, &atlasMem));
    VK(vkBindImageMemory(device, atlasImg, atlasMem, 0));
    VkCommandBufferAllocateInfo cai{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
    cai.commandPool = pool;
    cai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    cai.commandBufferCount = 1;
    VkCommandBuffer cmd;
    VK(vkAllocateCommandBuffers(device, &cai, &cmd));
    VkCommandBufferBeginInfo cbi{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    cbi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    vkBeginCommandBuffer(cmd, &cbi);
    VkImageMemoryBarrier bar{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
    bar.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    bar.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    bar.srcQueueFamilyIndex = bar.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    bar.image = atlasImg;
    bar.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, (uint32_t)MIPS, 0, (uint32_t)LAYERS};
    bar.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0, nullptr, 1, &bar);
    vkCmdCopyBufferToImage(cmd, staging.buf, atlasImg, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, (uint32_t)regs.size(), regs.data());
    bar.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    bar.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    bar.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    bar.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 0, nullptr, 0, nullptr, 1, &bar);
    vkEndCommandBuffer(cmd);
    VkSubmitInfo si{VK_STRUCTURE_TYPE_SUBMIT_INFO};
    si.commandBufferCount = 1;
    si.pCommandBuffers = &cmd;
    VK(vkQueueSubmit(queue, 1, &si, VK_NULL_HANDLE));
    vkQueueWaitIdle(queue);
    vkFreeCommandBuffers(device, pool, 1, &cmd);
    freeBuf(device, staging);
    VkImageViewCreateInfo vci{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
    vci.image = atlasImg;
    vci.viewType = VK_IMAGE_VIEW_TYPE_2D_ARRAY;
    vci.format = VK_FORMAT_R8G8B8A8_SRGB;
    vci.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, (uint32_t)MIPS, 0, (uint32_t)LAYERS};
    VK(vkCreateImageView(device, &vci, nullptr, &atlasView));
    VkSamplerCreateInfo sci{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
    sci.magFilter = VK_FILTER_NEAREST;  // crisp pixels up close
    sci.minFilter = VK_FILTER_LINEAR;   // smoothly smaller copies far away
    sci.mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR;
    sci.maxLod = (float)(MIPS - 1);
    sci.anisotropyEnable = aniso ? VK_TRUE : VK_FALSE;
    sci.maxAnisotropy = aniso ? 8.0f : 1.0f;
    sci.addressModeU = sci.addressModeV = sci.addressModeW = VK_SAMPLER_ADDRESS_MODE_REPEAT;
    VK(vkCreateSampler(device, &sci, nullptr, &atlasSampler));
}
