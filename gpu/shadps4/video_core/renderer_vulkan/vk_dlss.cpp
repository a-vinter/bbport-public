// SPDX-License-Identifier: GPL-2.0-or-later
#include "video_core/renderer_vulkan/vk_dlss.h"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <mutex>

#ifdef BB_HAS_DLSS
#include "nvsdk_ngx_helpers_vk.h"
#endif

namespace Vulkan {

#ifdef BB_HAS_DLSS
namespace {
constexpr const char* ProjectId = "e2388db2-40cc-4b9a-a2d2-50931402a95f";

void Log(const char* message, NVSDK_NGX_Logging_Level, NVSDK_NGX_Feature) {
    if (const char* debug = std::getenv("BB_DLSS_DEBUG"); debug && debug[0] == '1') {
        static std::mutex mutex;
        std::scoped_lock lock{mutex};
        std::fprintf(stderr, "DLSS NGX: %s\n", message);
    }
}

struct Configuration {
    std::wstring library_path, cache_path;
    const wchar_t* paths[1]{};
    NVSDK_NGX_FeatureCommonInfo common{};
    NVSDK_NGX_FeatureDiscoveryInfo discovery{};

    Configuration() {
        const char* library = std::getenv("BB_DLSS_PATH");
        library_path = std::filesystem::path(library && library[0] ? library : BB_DLSS_DEFAULT_PATH).wstring();
        std::filesystem::path cache;
        if (const char* path = std::getenv("BB_DLSS_CACHE"); path && path[0]) cache = path;
        else if (const char* data = std::getenv("BB_DATA_DIR"); data && data[0]) cache = std::filesystem::path(data) / "ngx";
        else if (const char* home = std::getenv("HOME"); home && home[0]) cache = std::filesystem::path(home) / ".cache/bbport/ngx";
        else cache = std::filesystem::temp_directory_path() / "bbport-ngx";
        std::error_code error;
        std::filesystem::create_directories(cache, error);
        cache_path = cache.wstring();
        paths[0] = library_path.c_str();
        common.PathListInfo = {paths, 1};
        common.LoggingInfo = {Log, NVSDK_NGX_LOGGING_LEVEL_OFF, true};
        discovery.SDKVersion = NVSDK_NGX_Version_API;
        discovery.FeatureID = NVSDK_NGX_Feature_SuperSampling;
        discovery.Identifier.IdentifierType = NVSDK_NGX_Application_Identifier_Type_Project_Id;
        discovery.Identifier.v.ProjectDesc = {ProjectId, NVSDK_NGX_ENGINE_TYPE_CUSTOM, "bbport-local-1"};
        discovery.ApplicationDataPath = cache_path.c_str();
        discovery.FeatureInfo = &common;
    }
};

NVSDK_NGX_PerfQuality_Value Quality(int preset) {
    switch (preset) {
    case 0: return NVSDK_NGX_PerfQuality_Value_DLAA;
    case 2: return NVSDK_NGX_PerfQuality_Value_Balanced;
    case 3: return NVSDK_NGX_PerfQuality_Value_MaxPerf;
    case 4: return NVSDK_NGX_PerfQuality_Value_UltraPerformance;
    default: return NVSDK_NGX_PerfQuality_Value_MaxQuality;
    }
}

NVSDK_NGX_Resource_VK Describe(const DlssUpscaler::Image& image, bool write) {
    return NVSDK_NGX_Create_ImageView_Resource_VK(image.view, image.image,
        {image.aspect, 0, 1, 0, 1}, image.format, image.width, image.height, write);
}
} // namespace

struct DlssUpscaler::Impl {
    Configuration configuration;
    VkDevice device{};
    NVSDK_NGX_Parameter* capabilities{};
    NVSDK_NGX_Parameter* parameters{};
    NVSDK_NGX_Handle* handle{};
    bool initialized = false, available = false;
    const char* problem = "NGX is not initialized";
    uint32_t width = 0, height = 0, output_width = 0, output_height = 0;
    int preset = -1;
    bool hdr = false;
    uint64_t frames = 0;

    bool Check(NVSDK_NGX_Result result, const char* operation, const char* reason) {
        if (!NVSDK_NGX_FAILED(result)) return true;
        std::printf("DLSS: %s failed (NGX 0x%08x); using FSR 3.1\n", operation, unsigned(result));
        problem = reason;
        available = false;
        return false;
    }
};

DlssUpscaler::DlssUpscaler(VkInstance instance, VkPhysicalDevice physical, VkDevice device,
                           PFN_vkGetInstanceProcAddr gipa, PFN_vkGetDeviceProcAddr gdpa)
    : impl{std::make_unique<Impl>()} {
    auto& state = *impl;
    state.device = device;
    const auto& config = state.configuration;
    if (!state.Check(NVSDK_NGX_VULKAN_Init_with_ProjectID(ProjectId, NVSDK_NGX_ENGINE_TYPE_CUSTOM,
            "bbport-local-1", config.cache_path.c_str(), instance, physical, device, gipa, gdpa,
            &config.common), "initialization", "NGX initialization failed; check the NVIDIA driver and DLSS library")) return;
    state.initialized = true;
    if (!state.Check(NVSDK_NGX_VULKAN_GetCapabilityParameters(&state.capabilities),
                     "capability query", "NGX capability query failed")) return;
    int supported = 0, driver_update = 0;
    state.capabilities->Get(NVSDK_NGX_Parameter_SuperSampling_Available, &supported);
    state.capabilities->Get(NVSDK_NGX_Parameter_SuperSampling_NeedsUpdatedDriver, &driver_update);
    if (!supported) {
        state.problem = driver_update ? "NVIDIA driver update required" : "DLSS Super Resolution unavailable; check RTX GPU and DLSS library";
        std::printf("DLSS: unavailable (driver update required: %d)\n", driver_update);
        return;
    }
    if (!state.Check(NVSDK_NGX_VULKAN_AllocateParameters(&state.parameters),
                     "parameter allocation", "NGX parameter allocation failed")) return;
    state.available = true;
    state.problem = nullptr;
    std::printf("DLSS: native Linux/Vulkan Super Resolution available\n");
}

DlssUpscaler::~DlssUpscaler() {
    Reset();
    if (impl->parameters) NVSDK_NGX_VULKAN_DestroyParameters(impl->parameters);
    if (impl->capabilities) NVSDK_NGX_VULKAN_DestroyParameters(impl->capabilities);
    if (impl->initialized) NVSDK_NGX_VULKAN_Shutdown1(impl->device);
}

bool DlssUpscaler::Available() const { return impl->available; }
const char* DlssUpscaler::Problem() const { return impl->problem; }

void DlssUpscaler::Reset() {
    if (impl->handle) {
        NVSDK_NGX_VULKAN_ReleaseFeature(impl->handle);
        impl->handle = nullptr;
    }
    impl->frames = 0;
}

bool DlssUpscaler::Record(VkCommandBuffer command, const Frame& frame) {
    auto& state = *impl;
    if (!state.available) return false;
    if (state.handle && (state.width != frame.width || state.height != frame.height ||
            state.output_width != frame.output.width || state.output_height != frame.output.height ||
            state.hdr != frame.hdr || state.preset != frame.preset)) {
        state.problem = "DLSS context dimensions changed without a GPU completion wait";
        state.available = false;
        return false;
    }
    if (!state.handle) {
        NVSDK_NGX_DLSS_Create_Params create{};
        create.Feature = {frame.width, frame.height, frame.output.width, frame.output.height, Quality(frame.preset)};
        create.InFeatureCreateFlags = NVSDK_NGX_DLSS_Feature_Flags_MVLowRes;
        if (frame.hdr) create.InFeatureCreateFlags |= NVSDK_NGX_DLSS_Feature_Flags_IsHDR | NVSDK_NGX_DLSS_Feature_Flags_AutoExposure;
        if (!state.Check(NGX_VULKAN_CREATE_DLSS_EXT1(state.device, command, 1, 1, &state.handle,
                state.parameters, &create), "feature creation", "DLSS feature creation failed")) return false;
        state.width = frame.width; state.height = frame.height;
        state.output_width = frame.output.width; state.output_height = frame.output.height;
        state.preset = frame.preset; state.hdr = frame.hdr;
        std::printf("DLSS: context %ux%u -> %ux%u (%s, preset %d)\n", frame.width, frame.height,
                    frame.output.width, frame.output.height, frame.hdr ? "HDR" : "LDR", frame.preset);
    }
    auto color = Describe(frame.color, false), depth = Describe(frame.depth, false);
    auto motion = Describe(frame.motion, false), output = Describe(frame.output, true);
    NVSDK_NGX_VK_DLSS_Eval_Params evaluate{};
    evaluate.Feature.pInColor = &color;
    evaluate.Feature.pInOutput = &output;
    evaluate.pInDepth = &depth;
    evaluate.pInMotionVectors = &motion;
    evaluate.InJitterOffsetX = frame.jitter_x;
    evaluate.InJitterOffsetY = frame.jitter_y;
    evaluate.InRenderSubrectDimensions = {frame.width, frame.height};
    evaluate.InReset = frame.reset || state.frames == 0;
    evaluate.InMVScaleX = 1.0f; evaluate.InMVScaleY = 1.0f;
    evaluate.InPreExposure = 1.0f; evaluate.InExposureScale = 1.0f;
    evaluate.InFrameTimeDeltaInMsec = frame.frame_ms;
    if (!state.Check(NGX_VULKAN_EVALUATE_DLSS_EXT(command, state.handle, state.parameters, &evaluate),
                     "evaluation", "DLSS evaluation failed")) return false;
    if (++state.frames == 1 || state.frames % 300 == 0) {
        std::printf("DLSS: evaluated %llu frames (%ux%u -> %ux%u, jitter %.3f,%.3f, reset %d)\n",
                    static_cast<unsigned long long>(state.frames), frame.width, frame.height,
                    frame.output.width, frame.output.height, frame.jitter_x, frame.jitter_y, evaluate.InReset);
    }
    return true;
}

std::vector<std::string> DlssUpscaler::InstanceExtensions() {
    Configuration config;
    uint32_t count = 0;
    VkExtensionProperties* properties = nullptr;
    std::vector<std::string> result;
    if (!NVSDK_NGX_FAILED(NVSDK_NGX_VULKAN_GetFeatureInstanceExtensionRequirements(&config.discovery, &count, &properties))) {
        for (uint32_t i = 0; i < count; ++i) result.emplace_back(properties[i].extensionName);
    }
    return result;
}

std::vector<std::string> DlssUpscaler::DeviceExtensions(VkInstance instance, VkPhysicalDevice physical) {
    Configuration config;
    uint32_t count = 0;
    VkExtensionProperties* properties = nullptr;
    std::vector<std::string> result;
    if (!NVSDK_NGX_FAILED(NVSDK_NGX_VULKAN_GetFeatureDeviceExtensionRequirements(instance, physical,
            &config.discovery, &count, &properties))) {
        for (uint32_t i = 0; i < count; ++i) result.emplace_back(properties[i].extensionName);
    }
    return result;
}
#else
struct DlssUpscaler::Impl {};
DlssUpscaler::DlssUpscaler(VkInstance, VkPhysicalDevice, VkDevice, PFN_vkGetInstanceProcAddr, PFN_vkGetDeviceProcAddr)
    : impl{std::make_unique<Impl>()} {}
DlssUpscaler::~DlssUpscaler() = default;
bool DlssUpscaler::Available() const { return false; }
const char* DlssUpscaler::Problem() const { return "This build has no NVIDIA NGX SDK; using FSR 3.1"; }
void DlssUpscaler::Reset() {}
bool DlssUpscaler::Record(VkCommandBuffer, const Frame&) { return false; }
std::vector<std::string> DlssUpscaler::InstanceExtensions() { return {}; }
std::vector<std::string> DlssUpscaler::DeviceExtensions(VkInstance, VkPhysicalDevice) { return {}; }
#endif

} // namespace Vulkan
