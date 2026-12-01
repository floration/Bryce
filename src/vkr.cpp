// Vulkan renderer: swapchain, pipelines, procedural meshes, font atlas, per-frame drawing.
#include "vkr.h"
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

void logf(const char* fmt, ...) {
    if (!g_log) g_log = fopen((exeDir() + "bryce_log.txt").c_str(), "w");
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
    VK(vkCreateInstance(&ici, nullptr, &instance));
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
    if (!n) fatal("No Vulkan GPU found");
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
    VkPhysicalDeviceFeatures feats{};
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
    att[0].loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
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
    VK(vkCreatePipelineLayout(device, &plci, nullptr, &layout));

    pSky = makePipeline("sky.vert.spv", "sky_composite.frag.spv", 2, false, true, false);  // upsampled sky, only where nothing was drawn
    if (!skyPass) { createSkyTarget(); destroySkyTarget(); }  // window may start minimised: make sure the pass exists
    pSkyHalf = makePipeline("sky.vert.spv", "sky.frag.spv", 2, false, false, false, skyPass);
    pTerrain = makePipeline("terrain.vert.spv", "lit.frag.spv", 0, false, true, true);
    pObj = makePipeline("object.vert.spv", "lit.frag.spv", 1, false, true, true);
    pBlend = makePipeline("object.vert.spv", "lit.frag.spv", 1, true, true, false);
    pHud = makePipeline("hud.vert.spv", "hud.frag.spv", 3, true, false, false);
    pShadowT = makeShadowPipeline("shadow_terrain.vert.spv", 0);
    pShadowO = makeShadowPipeline("shadow_object.vert.spv", 1);

    VkCommandPoolCreateInfo cpci{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
    cpci.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    cpci.queueFamilyIndex = qfam;
    VK(vkCreateCommandPool(device, &cpci, nullptr, &pool));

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

VkShaderModule Renderer::loadShader(const char* name) {
    std::string path = exeDir() + "shaders\\" + name;
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) fatal(("Missing shader: " + path).c_str());
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    std::vector<uint32_t> code((sz + 3) / 4);
    fread(code.data(), 1, sz, f);
    fclose(f);
    VkShaderModuleCreateInfo ci{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
    ci.codeSize = sz;
    ci.pCode = code.data();
    VkShaderModule m;
    VK(vkCreateShaderModule(device, &ci, nullptr, &m));
    return m;
}

// kind: 0 terrain, 1 instanced object, 2 sky (no input), 3 hud
VkPipeline Renderer::makePipeline(const char* vsName, const char* fsName, int kind, bool blend, bool depthTest, bool depthWrite, VkRenderPass pass) {
    VkShaderModule vs = loadShader(vsName), fs = loadShader(fsName);
    VkPipelineShaderStageCreateInfo st[2]{};
    st[0].sType = st[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    st[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
    st[0].module = vs;
    st[0].pName = "main";
    st[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    st[1].module = fs;
    st[1].pName = "main";

    std::vector<VkVertexInputBindingDescription> binds;
    std::vector<VkVertexInputAttributeDescription> attrs;
    if (kind == 0 || kind == 1) {
        binds.push_back({0, sizeof(Vertex), VK_VERTEX_INPUT_RATE_VERTEX});
        attrs.push_back({0, 0, VK_FORMAT_R32G32B32_SFLOAT, 0});
        attrs.push_back({1, 0, VK_FORMAT_R32G32B32_SFLOAT, 12});
        attrs.push_back({2, 0, VK_FORMAT_R32G32B32_SFLOAT, 24});
        if (kind == 0) attrs.push_back({9, 0, VK_FORMAT_R32G32B32_SFLOAT, 36});  // u, v, tile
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
    rs.cullMode = VK_CULL_MODE_NONE;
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

// Render ASCII 32..127 with GDI (Consolas) into an alpha atlas and upload it.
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
    HFONT font = CreateFontA(-28, 0, 0, 0, FW_BOLD, 0, 0, 0, ANSI_CHARSET, 0, 0, ANTIALIASED_QUALITY, FIXED_PITCH | FF_MODERN, "Consolas");
    HGDIOBJ oldF = SelectObject(dc, font);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, RGB(255, 255, 255));
    TEXTMETRICA tm;
    GetTextMetricsA(dc, &tm);
    fontAdvance = tm.tmAveCharWidth;
    fontCellW = 24;
    fontCellH = 36;
    for (int c = 32; c < 128; c++) {
        int idx = c - 32, cx = (idx % 16) * fontCellW, cy = (idx / 16) * fontCellH;
        char ch = (char)c;
        TextOutA(dc, cx, cy + (fontCellH - tm.tmHeight) / 2, &ch, 1);
    }
    GdiFlush();
    std::vector<uint8_t> px(atlasW * atlasH * 4);
    const uint8_t* src = (const uint8_t*)bits;
    for (int i = 0; i < atlasW * atlasH; i++) {
        px[i * 4 + 0] = px[i * 4 + 1] = px[i * 4 + 2] = 255;
        px[i * 4 + 3] = src[i * 4 + 1];
    }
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

void Renderer::render(const FrameUBO& ubo, const std::vector<int>& slots, const std::vector<int>& shadowSlots, DrawLists& dl) {
    if (needResize || !swapchain) {
        needResize = false;
        recreateSwapchain();
    }
    if (!swapchain || !width || !height) { Sleep(10); return; }
    Frame& F = frames[cur];
    vkWaitForFences(device, 1, &F.fence, VK_TRUE, UINT64_MAX);
    uint32_t img = 0;
    VkResult r = vkAcquireNextImageKHR(device, swapchain, UINT64_MAX, F.imgAvail, VK_NULL_HANDLE, &img);
    if (r == VK_ERROR_OUT_OF_DATE_KHR) { needResize = true; return; }
    vkResetFences(device, 1, &F.fence);
    // Free terrain meshes the GPU can no longer be using.
    for (size_t i = 0; i < tdead.size();) {
        if (frameNo > tdead[i].second + FRAMES + 1) {
            TMesh& t = tmeshes[tdead[i].first];
            freeBuf(device, t.vb);
            t = TMesh{};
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
    if (hn) memcpy(F.hud.map, dl.hud.data(), hn * sizeof(HudVert));

    VkCommandBuffer cmd = F.cmd;
    vkResetCommandBuffer(cmd, 0);
    VkCommandBufferBeginInfo bi{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    vkBeginCommandBuffer(cmd, &bi);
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
    // ---- shadow pass: depth from the sun/moon ----
    {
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
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pTerrain);
    drawTerrain(cmd, slots);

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
    // Sky after opaque geometry: depth test keeps the expensive shader to visible sky pixels.
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pSky);
    vkCmdDraw(cmd, 3, 1, 0, 0);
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

    if (hn) {
        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pHud);
        vkCmdBindVertexBuffers(cmd, 0, 1, &F.hud.buf, &zero);
        vkCmdDraw(cmd, hn, 1, 0, 0);
    }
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
    for (auto& t : tmeshes) if (t.vb.buf) freeBuf(device, t.vb);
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
    for (VkPipeline p : {pTerrain, pObj, pBlend, pSky, pHud}) vkDestroyPipeline(device, p, nullptr);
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
    binds.push_back({0, sizeof(Vertex), VK_VERTEX_INPUT_RATE_VERTEX});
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
int Renderer::uploadTerrain(const Vertex* v, uint32_t vertCount) {
    uint32_t quads = std::min(vertCount / 4, MAX_TERRAIN_QUADS);
    if (!quads) return -1;
    int id;
    if (!tfree.empty()) { id = tfree.back(); tfree.pop_back(); }
    else { id = (int)tmeshes.size(); tmeshes.push_back({}); }
    TMesh& t = tmeshes[id];
    t.vb = makeBuffer((VkDeviceSize)quads * 4 * sizeof(Vertex), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, true);
    memcpy(t.vb.map, v, (size_t)quads * 4 * sizeof(Vertex));
    t.quads = quads;
    t.live = true;
    return id;
}
void Renderer::releaseTerrain(int id) {
    if (id < 0 || id >= (int)tmeshes.size() || !tmeshes[id].live) return;
    tmeshes[id].live = false;
    tdead.push_back({id, frameNo});
}
void Renderer::drawTerrain(VkCommandBuffer cmd, const std::vector<int>& ids) {
    vkCmdBindIndexBuffer(cmd, quadIB.buf, 0, VK_INDEX_TYPE_UINT32);
    VkDeviceSize zero = 0;
    for (int id : ids) {
        if (id < 0 || id >= (int)tmeshes.size()) continue;
        TMesh& t = tmeshes[id];
        if (!t.vb.buf) continue;
        vkCmdBindVertexBuffers(cmd, 0, 1, &t.vb.buf, &zero);
        vkCmdDrawIndexed(cmd, t.quads * 6, 1, 0, 0, 0);
    }
}

// ---------------- block texture atlas (procedural 16x16 tiles) ----------------
// Each texel is a colour multiplier stored at half scale (128 = 1.0) so tiles can both darken and brighten.
void Renderer::createAtlas() {
    const int A = 256, T = 16;  // 16x16 tiles of 16x16 texels
    std::vector<uint8_t> px(A * A * 4, 128);
    auto h = [](int x, int y, int t) { uint32_t v = ((uint32_t)x * 73856093u) ^ ((uint32_t)y * 19349663u) ^ ((uint32_t)t * 83492791u); v ^= v >> 13; v *= 0x5bd1e995; v ^= v >> 15; return (v & 1023) / 1023.0f; };
    auto put = [&](int tile, int x, int y, float r, float g, float b, bool solid = true) {
        int tx = (tile % 16) * T + x, ty = (tile / 16) * T + y;
        uint8_t* p = &px[(ty * A + tx) * 4];
        p[0] = (uint8_t)std::min(255.0f, r * 128.0f); p[1] = (uint8_t)std::min(255.0f, g * 128.0f); p[2] = (uint8_t)std::min(255.0f, b * 128.0f); p[3] = solid ? 255 : 0;
    };
    // soft 2-texel clumps on top of per-texel noise
    auto clump = [&](int x, int y, int t) { return 0.6f * h(x / 2, y / 2, t + 31) + 0.4f * h(x, y, t); };
    for (int t = 0; t < TL_COUNT; t++)
        for (int y = 0; y < T; y++)
            for (int x = 0; x < T; x++) {
                float n = h(x, y, t), c = clump(x, y, t), v = 1.0f;
                float r = 1, g = 1, b = 1;
                bool solid = true;
                switch (t) {
                case TL_GRASS_TOP: v = 0.8f + 0.36f * c; if (n > 0.9f) v *= 1.15f; if (n < 0.06f) v *= 0.8f; break;
                case TL_GRASS_SIDE: {
                    v = 0.8f + 0.35f * c;
                    int fringe = 3 + (h(x, 0, t + 5) > 0.5f) + (h(x, 1, t + 6) > 0.75f) * 2;  // ragged green edge
                    if (y < fringe) { r = 0.9f; g = 1.9f; b = 0.85f; v = 0.85f + 0.3f * n; }
                    break;
                }
                case TL_DIRT: v = 0.78f + 0.4f * c; if (n > 0.93f) v = 0.6f; if (n < 0.04f) v = 1.2f; break;
                case TL_SAND: v = 0.9f + 0.18f * c; if (n > 0.96f) v = 0.8f; break;
                case TL_STONE: v = 0.8f + 0.3f * n; if (h(x / 3, y / 3, t + 9) > 0.72f) v *= 0.8f; if (h(x / 4, y / 2, t + 12) > 0.85f) v *= 1.12f; break;
                case TL_SNOW: v = 0.95f + 0.08f * c; break;
                case TL_SNOW_SIDE: {
                    v = 0.85f + 0.25f * n;
                    int fringe = 3 + (h(x, 0, t + 5) > 0.45f) * 2;
                    if (y < fringe) { r = 1.7f; g = 1.75f; b = 1.8f; v = 0.97f + 0.05f * n; }
                    break;
                }
                case TL_PLANKS: {
                    int row = y / 4;
                    bool seam = (y % 4) == 3 || x == ((row * 7 + 3) % T);
                    v = seam ? 0.68f : 0.92f + 0.1f * h(x / 3, y, t) + 0.06f * n;
                    if (!seam && h(x, row, t + 3) > 0.94f) v = 0.75f;  // knots
                    break;
                }
                case TL_BRICKS: {
                    int row = y / 4;
                    bool mortar = (y % 4) == 3 || ((x + (row % 2) * 4) % 8) == 0;
                    v = mortar ? 1.35f : 0.82f + 0.12f * h((x + (row % 2) * 4) / 8, row, t) + 0.12f * n;
                    break;
                }
                case TL_LOG_SIDE: v = ((x % 4 == 0) ? 0.72f : (x % 4 == 2 ? 0.9f : 1.0f)) * (0.88f + 0.18f * h(x, y / 3, t)); break;
                case TL_BIRCH_SIDE: v = 1.0f - 0.08f * n; if (h(x / 2, y / 3, t) > 0.8f) v = 0.22f; if ((y % 5 == 0) && h(x, y, t + 7) > 0.6f) v = 0.6f; break;
                case TL_LOG_TOP: {
                    float dx = x - 7.5f, dy = y - 7.5f, d = std::sqrt(dx * dx + dy * dy);
                    v = (((int)(d / 1.5f)) % 2 ? 0.86f : 1.08f) * (0.95f + 0.1f * n);
                    if (d > 6.8f) v = 0.65f + 0.1f * n;  // bark rim
                    break;
                }
                case TL_LEAVES: v = n > 0.85f ? 0.4f : 0.72f + 0.5f * c; break;
                case TL_NEEDLES: v = ((x + y * 3) % 4 == 0) ? 1.15f + 0.1f * n : 0.7f + 0.35f * c; break;
                case TL_CACTUS:
                    v = (x == 2 || x == 7 || x == 12) ? 0.72f : 1.0f + 0.12f * n;
                    if ((x == 2 || x == 7 || x == 12) && y % 4 == 1) v = 1.6f;  // spines
                    break;
                case TL_CHEST_SIDE: v = (y <= 1 || y >= 14 || x <= 1 || x >= 14) ? 0.68f : (y == 6 ? 0.7f : 0.95f + 0.1f * h(x / 3, y, t) + 0.05f * n); break;
                case TL_CHEST_FRONT:
                    v = (y <= 1 || y >= 14 || x <= 1 || x >= 14) ? 0.68f : 0.95f + 0.1f * h(x / 3, y, t) + 0.05f * n;
                    if (y == 6) v = 0.6f;
                    if (x >= 6 && x <= 9 && y >= 5 && y <= 9) { r = 2.0f; g = 1.6f; b = 0.6f; v = (x == 6 || x == 9 || y == 5 || y == 9) ? 0.75f : 1.0f; }  // latch
                    break;
                case TL_CHEST_TOP: v = (x <= 1 || x >= 14 || y <= 1 || y >= 14) ? 0.68f : 0.95f + 0.1f * h(x / 3, y, t) + 0.05f * n; break;
                case TL_ORE_COPPER: case TL_ORE_IRON: case TL_ORE_GOLD: case TL_ORE_CRYSTAL: case TL_ORE_RUBY: {
                    // stone with coloured flecks; the vertex colour is the stone grey, so flecks are ore/stone ratios
                    static const float OC[5][3] = {{0.95f, 0.5f, 0.25f}, {0.85f, 0.72f, 0.62f}, {1.0f, 0.82f, 0.2f}, {0.35f, 0.9f, 1.0f}, {1.0f, 0.15f, 0.3f}};
                    const float* oc = OC[t - TL_ORE_COPPER];
                    v = 0.8f + 0.3f * h(x, y, TL_STONE);
                    if (h(x / 3, y / 3, TL_STONE + 9) > 0.72f) v *= 0.8f;
                    bool fleck = h(x / 2, y / 2, t + 50) > 0.6f && h(x, y, t + 70) > 0.3f;
                    if (fleck) { r = oc[0] / 0.5f; g = oc[1] / 0.48f; b = oc[2] / 0.46f; v = h(x, y, t + 90) > 0.5f ? 0.95f : 0.78f; }
                    break;
                }
                case TL_FURNACE_SIDE: case TL_FURNACE_FRONT: case TL_FURNACE_TOP: {
                    // cobbled stone with a rim; the front has a dark firebox and a grate
                    v = 0.78f + 0.3f * h(x / 2, y / 2, TL_STONE + 40) + 0.08f * n;
                    if (x == 0 || x == 15 || y == 0 || y == 15) v = 0.62f;
                    if (t == TL_FURNACE_FRONT) {
                        if (y >= 8 && y <= 13 && x >= 3 && x <= 12) v = (y == 8 || x == 3 || x == 12) ? 0.45f : 0.16f;
                        if (y >= 3 && y <= 5 && x >= 4 && x <= 11 && (x % 2 == 0)) v = 0.3f;
                    }
                    if (t == TL_FURNACE_TOP && x >= 5 && x <= 10 && y >= 5 && y <= 10) v = 0.55f;
                    break;
                }
                case TL_COBBLE: {  // irregular rounded stones with dark gaps
                    int row = y / 4, ox = (row % 2) * 2;
                    int cx = (x + ox) / 4;
                    bool gap = (y % 4 == 0) || ((x + ox) % 4 == 0 && h(cx, row, t + 3) > 0.35f);
                    v = gap ? 0.5f : 0.78f + 0.32f * h(cx, row, t) + 0.1f * n;
                    break;
                }
                case TL_SMOOTH_STONE: v = 0.95f + 0.06f * n; if (y == 0 || y == 15) v = 0.78f; if (x == 0 || x == 15) v = 0.86f; break;
                case TL_CLAY: v = 0.92f + 0.12f * c; if (n > 0.95f) v = 0.82f; break;
                case TL_GLASS: {
                    solid = x == 0 || x == 15 || y == 0 || y == 15 || (x - y == 7 && x >= 9 && x <= 12) || (x - y == 9 && x >= 12 && x <= 13);
                    v = (x == 0 || x == 15 || y == 0 || y == 15) ? 1.05f : 1.4f;
                    break;
                }
                case TL_GRAVEL: v = n < 0.18f ? 0.45f : 0.6f + 0.55f * h(x / 2, y / 2, t) + 0.1f * n; break;
                case TL_RED_BRICKS: {
                    int row = y / 4;
                    bool mortar = (y % 4) == 3 || ((x + (row % 2) * 4) % 8) == 0;
                    if (mortar) { r = 1.4f; g = 2.2f; b = 2.3f; v = 0.72f; }  // pale mortar against the red tint
                    else v = 0.85f + 0.12f * h((x + (row % 2) * 4) / 8, row, t) + 0.1f * n;
                    break;
                }
                case TL_SAPLING: {  // a small sprout: stem and a few leaves, tinted per tree
                    solid = false;
                    bool stem = (x == 7 || x == 8) && y >= 8;
                    float dx = x - 7.5f, dy = y - 6.0f;
                    bool leaf = dx * dx * 0.6f + dy * dy < 16.0f && n > 0.25f;
                    bool side = (y == 10 && (x == 4 || x == 5 || x == 10 || x == 11)) || (y == 11 && (x == 5 || x == 10));
                    if (stem) { solid = true; r = 0.8f; g = 0.55f; b = 0.45f; v = 0.9f; }
                    else if (leaf || side) { solid = true; v = 0.75f + 0.45f * c; }
                    break;
                }
                case TL_GEN_SIDE: case TL_MINER_SIDE: case TL_PLACER_SIDE: case TL_SOLAR_SIDE: case TL_SOLAR_FRONT:
                case TL_GEN_TOP: case TL_MINER_TOP: case TL_PLACER_TOP: case TL_HOPPER:
                case TL_GEN_FRONT: case TL_MINER_FRONT: case TL_PLACER_FRONT: case TL_SOLAR_TOP: {
                    // brushed metal panel with a dark rim and corner rivets; fronts and tops get their own feature
                    v = 0.9f + 0.08f * h(x, y / 4, t) + 0.04f * n;
                    bool rim = x == 0 || x == 15 || y == 0 || y == 15;
                    if (rim) v = 0.55f;
                    if ((x == 2 || x == 13) && (y == 2 || y == 13)) v = 1.25f;
                    if (t == TL_HOPPER) { v = 0.6f + 0.1f * n; if (rim) v = 0.4f; if (x >= 4 && x <= 11 && y >= 4 && y <= 11) v = 0.25f; }
                    if (t == TL_GEN_FRONT && x >= 4 && x <= 11 && y >= 6 && y <= 12) {  // a fire window
                        bool bar = x == 6 || x == 9;
                        if (bar) v = 0.4f;
                        else { r = 2.0f; g = 1.1f; b = 0.4f; v = 0.7f + 0.3f * n; }
                    }
                    if (t == TL_GEN_TOP && (x == 4 || x == 11) && y > 3 && y < 12) v = 0.45f;  // vents
                    if (t == TL_MINER_FRONT) {  // a drill bit: concentric teeth
                        float dx = x - 7.5f, dy = y - 7.5f, d = std::sqrt(dx * dx + dy * dy);
                        if (d < 5.5f) { v = ((int)(d * 1.2f) % 2) ? 0.5f : 1.3f; r = 1.1f; g = 1.0f; b = 0.8f; }
                        if (d < 1.2f) v = 0.3f;
                    }
                    if (t == TL_MINER_TOP && x >= 5 && x <= 10 && y >= 5 && y <= 10) { r = 1.6f; g = 1.0f; b = 0.5f; v = 0.8f; }
                    if (t == TL_PLACER_FRONT && x >= 4 && x <= 11 && y >= 4 && y <= 11) v = (x == 4 || x == 11 || y == 4 || y == 11) ? 1.3f : 0.2f;  // a push plate
                    if (t == TL_PLACER_TOP && (x == 7 || x == 8 || y == 7 || y == 8) && x > 3 && x < 12 && y > 3 && y < 12) { r = 0.6f; g = 1.6f; b = 0.6f; v = 0.8f; }
                    if (t == TL_SOLAR_TOP) {  // blue photovoltaic cells in a silver grid
                        bool grid = x % 5 == 0 || y % 5 == 0;
                        if (!grid) { r = 0.45f; g = 0.65f; b = 1.6f; v = 0.55f + 0.15f * h(x / 5, y / 5, t) + 0.05f * n; }
                        else v = 1.1f;
                    }
                    break;
                }
                case TL_BONE_SIDE: v = (x % 5 == 2 ? 0.82f : 1.0f) * (0.94f + 0.08f * h(x, y / 4, t)); if (y == 0 || y == 15) v *= 0.85f; break;
                case TL_BONE_TOP: {
                    float dx = x - 7.5f, dy = y - 7.5f, d = std::sqrt(dx * dx + dy * dy);
                    v = d > 6.8f ? 0.82f : d < 2.5f ? 0.7f + 0.1f * n : 0.98f + 0.05f * n;  // marrow in the middle
                    break;
                }
                case TL_LADDER: {
                    bool rail = x == 2 || x == 3 || x == 12 || x == 13;
                    bool rung = (y % 4 == 1) && x > 3 && x < 12;
                    solid = rail || rung;
                    v = (rail ? (x == 2 || x == 12 ? 0.8f : 1.0f) : 0.95f) + 0.08f * n;
                    break;
                }
                case TL_TALLGRASS: {  // blades, tinted by the grass colour
                    solid = false;
                    static const int BX[7] = {1, 3, 5, 7, 9, 11, 14};
                    for (int k = 0; k < 7; k++) {
                        int hgt = 7 + (int)(h(k, 1, t) * 8), lean = (int)(h(k, 2, t) * 5) - 2;
                        int bx = BX[k] + ((15 - y) * lean) / 12;
                        if (x == bx && y >= 16 - hgt) { solid = true; v = 0.75f + 0.45f * (1.0f - y / 16.0f) + 0.1f * n; }
                    }
                    break;
                }
                case TL_FLOWER_YELLOW: case TL_FLOWER_RED: case TL_FLOWER_PURPLE: case TL_FLOWER_WHITE: case TL_FLOWER_ORANGE: case TL_FLOWER_BLUE: {
                    static const float FC[6][3] = {{1.0f, 0.9f, 0.25f}, {0.95f, 0.22f, 0.28f}, {0.68f, 0.4f, 1.0f}, {0.98f, 0.98f, 0.98f}, {1.0f, 0.52f, 0.12f}, {0.35f, 0.58f, 1.0f}};
                    const float* fc = FC[t - TL_FLOWER_YELLOW];
                    solid = false;
                    float dx = x - 7.5f, dy = y - 5.0f;
                    bool stem = (x == 7 || x == 8) && y >= 7;
                    bool leaf = (y == 11 && (x == 5 || x == 6 || x == 9 || x == 10)) || (y == 10 && (x == 4 || x == 11));
                    bool petal = dx * dx * 0.8f + dy * dy < 9.5f;
                    bool centre = dx * dx + dy * dy < 1.6f;
                    if (centre) { solid = true; r = 1.0f; g = 0.82f; b = 0.25f; }
                    else if (petal) { solid = true; r = fc[0]; g = fc[1]; b = fc[2]; v = 0.88f + 0.15f * n; }
                    else if (stem || leaf) { solid = true; r = 0.25f; g = 0.5f; b = 0.16f; v = 0.85f + 0.2f * n; }
                    break;
                }
                case TL_BUSH: {  // leafy clump on a short stem, tinted
                    float dx = x - 7.5f, dy = y - 8.0f;
                    solid = dx * dx + dy * dy * 1.3f < 44.0f && n > 0.18f;
                    v = 0.7f + 0.5f * c;
                    if ((x == 7 || x == 8) && y >= 13) { solid = true; v = 0.5f; }
                    break;
                }
                case TL_REED: {
                    solid = false;
                    static const int RX[3] = {4, 8, 11};
                    for (int k = 0; k < 3; k++)
                        if (x == RX[k] && y >= 2 + k) { solid = true; r = 0.35f; g = 0.48f; b = 0.18f; v = 0.85f + 0.2f * n; }
                    if ((x == 8 || x == 9) && y >= 2 && y <= 6) { solid = true; r = 0.42f; g = 0.26f; b = 0.12f; v = 1; }  // cattail head
                    break;
                }
                default: break;
                }
                put(t, x, y, r * v, g * v, b * v, solid);
            }

    blockPx = px;
    GpuBuf staging = makeBuffer(px.size(), VK_BUFFER_USAGE_TRANSFER_SRC_BIT, false);
    memcpy(staging.map, px.data(), px.size());
    VkImageCreateInfo ici{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    ici.imageType = VK_IMAGE_TYPE_2D;
    ici.format = VK_FORMAT_R8G8B8A8_UNORM;
    ici.extent = {(uint32_t)A, (uint32_t)A, 1};
    ici.mipLevels = 1;
    ici.arrayLayers = 1;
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
    bar.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    bar.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0, nullptr, 1, &bar);
    VkBufferImageCopy reg{};
    reg.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
    reg.imageExtent = {(uint32_t)A, (uint32_t)A, 1};
    vkCmdCopyBufferToImage(cmd, staging.buf, atlasImg, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &reg);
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
    vci.viewType = VK_IMAGE_VIEW_TYPE_2D;
    vci.format = VK_FORMAT_R8G8B8A8_UNORM;
    vci.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    VK(vkCreateImageView(device, &vci, nullptr, &atlasView));
    VkSamplerCreateInfo sci{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
    sci.magFilter = sci.minFilter = VK_FILTER_NEAREST;  // crisp pixels
    sci.addressModeU = sci.addressModeV = sci.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    VK(vkCreateSampler(device, &sci, nullptr, &atlasSampler));
}
