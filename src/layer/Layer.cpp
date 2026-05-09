#include "config/Config.h"
#include "diagnostics/Diagnostics.h"
#include "pipeline/PresentTracker.h"

#include <vulkan/vk_layer.h>
#include <vulkan/vulkan.h>

#include <cstring>
#include <mutex>
#include <string>
#include <unordered_map>

extern "C" {
VKAPI_ATTR VkResult VKAPI_CALL vkEnumerateInstanceLayerProperties(uint32_t*, VkLayerProperties*);
VKAPI_ATTR VkResult VKAPI_CALL vkEnumerateDeviceLayerProperties(VkPhysicalDevice, uint32_t*, VkLayerProperties*);
VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL vkGetInstanceProcAddr(VkInstance, const char*);
VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL vkGetDeviceProcAddr(VkDevice, const char*);
}

namespace {

using namespace frameforge_vk;

struct InstanceDispatch {
    PFN_vkGetInstanceProcAddr getInstanceProcAddr = nullptr;
    PFN_vkDestroyInstance destroyInstance = nullptr;
    PFN_vkCreateDevice createDevice = nullptr;
    PFN_vkGetPhysicalDeviceProperties getPhysicalDeviceProperties = nullptr;
    PFN_vkGetPhysicalDeviceProperties2 getPhysicalDeviceProperties2 = nullptr;
};

struct DeviceDispatch {
    PFN_vkGetDeviceProcAddr getDeviceProcAddr = nullptr;
    PFN_vkDestroyDevice destroyDevice = nullptr;
    PFN_vkGetDeviceQueue getDeviceQueue = nullptr;
    PFN_vkGetDeviceQueue2 getDeviceQueue2 = nullptr;
    PFN_vkCreateSwapchainKHR createSwapchain = nullptr;
    PFN_vkQueuePresentKHR queuePresent = nullptr;
};

std::mutex g_mutex;
std::unordered_map<void*, InstanceDispatch> g_instances;
std::unordered_map<void*, DeviceDispatch> g_devices;
std::unordered_map<void*, DeviceDispatch> g_queues;
std::unordered_map<VkQueue, DeviceDispatch> g_rawQueues;
InstanceDispatch g_mostRecentInstance;
DeviceDispatch g_mostRecentDevice;
Config g_config = ConfigLoader::LoadDefault();

constexpr const char* kLayerName = "VK_LAYER_FRAMEFORGE_diagnostics";
constexpr const char* kLayerDescription = "FrameForgeVK diagnostic no-op present timing layer";

template <typename T>
void* DispatchKey(T dispatchable)
{
    if (dispatchable == VK_NULL_HANDLE) {
        return nullptr;
    }
    return *reinterpret_cast<void**>(dispatchable);
}

void LogLookup(const char* kind, const char* name)
{
    if (!g_config.enabled || g_config.logLevel < 2 || name == nullptr) {
        return;
    }
    Diagnostics::Instance().Log(std::string(kind) + " requested: " + name);
}

void LogImportant(const std::string& message)
{
    if (g_config.enabled && g_config.logLevel >= 1) {
        Diagnostics::Instance().Log(message);
    }
}

bool IsImportantLookup(const char* name)
{
    return name != nullptr &&
        (std::strcmp(name, "vkCreateSwapchainKHR") == 0 ||
            std::strcmp(name, "vkGetPhysicalDeviceProperties") == 0 ||
            std::strcmp(name, "vkGetPhysicalDeviceProperties2") == 0 ||
            std::strcmp(name, "vkGetPhysicalDeviceProperties2KHR") == 0 ||
            std::strcmp(name, "vkAcquireNextImageKHR") == 0 ||
            std::strcmp(name, "vkAcquireNextImage2KHR") == 0 ||
            std::strcmp(name, "vkQueuePresentKHR") == 0);
}

void LogImportantLookup(const char* name)
{
    if (g_config.enabled && g_config.logLevel >= 1 && IsImportantLookup(name)) {
        Diagnostics::Instance().Log(std::string("lookup: ") + name);
    }
}

VkLayerInstanceCreateInfo* FindInstanceLayerInfo(const VkInstanceCreateInfo* createInfo)
{
    auto* layerInfo = reinterpret_cast<VkLayerInstanceCreateInfo*>(const_cast<void*>(createInfo->pNext));
    while (layerInfo != nullptr) {
        if (layerInfo->sType == VK_STRUCTURE_TYPE_LOADER_INSTANCE_CREATE_INFO &&
            layerInfo->function == VK_LAYER_LINK_INFO) {
            return layerInfo;
        }
        layerInfo = const_cast<VkLayerInstanceCreateInfo*>(
            reinterpret_cast<const VkLayerInstanceCreateInfo*>(layerInfo->pNext));
    }
    return nullptr;
}

VkLayerDeviceCreateInfo* FindDeviceLayerInfo(const VkDeviceCreateInfo* createInfo)
{
    auto* layerInfo = reinterpret_cast<VkLayerDeviceCreateInfo*>(const_cast<void*>(createInfo->pNext));
    while (layerInfo != nullptr) {
        if (layerInfo->sType == VK_STRUCTURE_TYPE_LOADER_DEVICE_CREATE_INFO &&
            layerInfo->function == VK_LAYER_LINK_INFO) {
            return layerInfo;
        }
        layerInfo = const_cast<VkLayerDeviceCreateInfo*>(
            reinterpret_cast<const VkLayerDeviceCreateInfo*>(layerInfo->pNext));
    }
    return nullptr;
}

VKAPI_ATTR VkResult VKAPI_CALL FrameForgeCreateInstance(
    const VkInstanceCreateInfo* createInfo,
    const VkAllocationCallbacks* allocator,
    VkInstance* instance)
{
    LogImportant("vkCreateInstance");
    const uint32_t apiVersion =
        createInfo != nullptr &&
            createInfo->pApplicationInfo != nullptr &&
            createInfo->pApplicationInfo->apiVersion != 0
        ? createInfo->pApplicationInfo->apiVersion
        : VK_API_VERSION_1_0;
    Diagnostics::Instance().Configure(g_config, apiVersion);

    auto* layerInfo = FindInstanceLayerInfo(createInfo);
    if (layerInfo == nullptr || layerInfo->u.pLayerInfo == nullptr) {
        return VK_ERROR_INITIALIZATION_FAILED;
    }

    PFN_vkGetInstanceProcAddr nextGipa = layerInfo->u.pLayerInfo->pfnNextGetInstanceProcAddr;
    layerInfo->u.pLayerInfo = layerInfo->u.pLayerInfo->pNext;

    auto nextCreateInstance = reinterpret_cast<PFN_vkCreateInstance>(nextGipa(nullptr, "vkCreateInstance"));
    if (nextCreateInstance == nullptr) {
        return VK_ERROR_INITIALIZATION_FAILED;
    }

    VkResult result = nextCreateInstance(createInfo, allocator, instance);
    if (result != VK_SUCCESS) {
        return result;
    }

    InstanceDispatch dispatch;
    dispatch.getInstanceProcAddr = nextGipa;
    dispatch.destroyInstance = reinterpret_cast<PFN_vkDestroyInstance>(nextGipa(*instance, "vkDestroyInstance"));
    dispatch.createDevice = reinterpret_cast<PFN_vkCreateDevice>(nextGipa(*instance, "vkCreateDevice"));
    dispatch.getPhysicalDeviceProperties =
        reinterpret_cast<PFN_vkGetPhysicalDeviceProperties>(nextGipa(*instance, "vkGetPhysicalDeviceProperties"));
    dispatch.getPhysicalDeviceProperties2 =
        reinterpret_cast<PFN_vkGetPhysicalDeviceProperties2>(nextGipa(*instance, "vkGetPhysicalDeviceProperties2"));

    std::scoped_lock lock(g_mutex);
    g_instances[DispatchKey(*instance)] = dispatch;
    g_mostRecentInstance = dispatch;
    LogImportant("created instance dispatch");
    return result;
}

VKAPI_ATTR void VKAPI_CALL FrameForgeDestroyInstance(
    VkInstance instance,
    const VkAllocationCallbacks* allocator)
{
    LogImportant("vkDestroyInstance");
    InstanceDispatch dispatch;
    {
        std::scoped_lock lock(g_mutex);
        auto it = g_instances.find(DispatchKey(instance));
        if (it != g_instances.end()) {
            dispatch = it->second;
            g_instances.erase(it);
        }
        if (g_instances.empty()) {
            g_mostRecentInstance = {};
        }
    }

    if (dispatch.destroyInstance != nullptr) {
        dispatch.destroyInstance(instance, allocator);
    }
}

VKAPI_ATTR VkResult VKAPI_CALL FrameForgeCreateDevice(
    VkPhysicalDevice physicalDevice,
    const VkDeviceCreateInfo* createInfo,
    const VkAllocationCallbacks* allocator,
    VkDevice* device)
{
    LogImportant("vkCreateDevice");
    auto* layerInfo = FindDeviceLayerInfo(createInfo);
    if (layerInfo == nullptr || layerInfo->u.pLayerInfo == nullptr) {
        return VK_ERROR_INITIALIZATION_FAILED;
    }

    PFN_vkGetInstanceProcAddr nextGipa = layerInfo->u.pLayerInfo->pfnNextGetInstanceProcAddr;
    PFN_vkGetDeviceProcAddr nextGdpa = layerInfo->u.pLayerInfo->pfnNextGetDeviceProcAddr;
    layerInfo->u.pLayerInfo = layerInfo->u.pLayerInfo->pNext;

    auto nextCreateDevice = reinterpret_cast<PFN_vkCreateDevice>(nextGipa(nullptr, "vkCreateDevice"));
    if (nextCreateDevice == nullptr) {
        return VK_ERROR_INITIALIZATION_FAILED;
    }

    VkResult result = nextCreateDevice(physicalDevice, createInfo, allocator, device);
    if (result != VK_SUCCESS) {
        return result;
    }

    DeviceDispatch dispatch;
    dispatch.getDeviceProcAddr = nextGdpa;
    dispatch.destroyDevice = reinterpret_cast<PFN_vkDestroyDevice>(nextGdpa(*device, "vkDestroyDevice"));
    dispatch.getDeviceQueue = reinterpret_cast<PFN_vkGetDeviceQueue>(nextGdpa(*device, "vkGetDeviceQueue"));
    dispatch.getDeviceQueue2 = reinterpret_cast<PFN_vkGetDeviceQueue2>(nextGdpa(*device, "vkGetDeviceQueue2"));
    dispatch.createSwapchain = reinterpret_cast<PFN_vkCreateSwapchainKHR>(nextGdpa(*device, "vkCreateSwapchainKHR"));
    dispatch.queuePresent = reinterpret_cast<PFN_vkQueuePresentKHR>(nextGdpa(*device, "vkQueuePresentKHR"));

    if (g_config.enabled) {
        PFN_vkGetPhysicalDeviceProperties getProperties = nullptr;
        {
            std::scoped_lock lock(g_mutex);
            auto instanceIt = g_instances.find(DispatchKey(physicalDevice));
            if (instanceIt != g_instances.end()) {
                getProperties = instanceIt->second.getPhysicalDeviceProperties;
            }
        }
        if (getProperties != nullptr) {
            VkPhysicalDeviceProperties properties{};
            getProperties(physicalDevice, &properties);
            Diagnostics::Instance().RecordPhysicalDevice(properties);
        }
    }

    std::scoped_lock lock(g_mutex);
    g_devices[DispatchKey(*device)] = dispatch;
    g_mostRecentDevice = dispatch;
    LogImportant("created device dispatch");
    return result;
}

VKAPI_ATTR void VKAPI_CALL FrameForgeDestroyDevice(
    VkDevice device,
    const VkAllocationCallbacks* allocator)
{
    LogImportant("vkDestroyDevice");
    DeviceDispatch dispatch;
    {
        std::scoped_lock lock(g_mutex);
        auto it = g_devices.find(DispatchKey(device));
        if (it != g_devices.end()) {
            dispatch = it->second;
            g_devices.erase(it);
        }
        if (g_devices.empty()) {
            g_queues.clear();
            g_rawQueues.clear();
            g_mostRecentDevice = {};
        }
    }

    if (dispatch.destroyDevice != nullptr) {
        dispatch.destroyDevice(device, allocator);
    }
}

VKAPI_ATTR void VKAPI_CALL FrameForgeGetDeviceQueue(
    VkDevice device,
    uint32_t queueFamilyIndex,
    uint32_t queueIndex,
    VkQueue* queue)
{
    LogImportant("vkGetDeviceQueue");
    DeviceDispatch dispatch;
    {
        std::scoped_lock lock(g_mutex);
        auto it = g_devices.find(DispatchKey(device));
        if (it != g_devices.end()) {
            dispatch = it->second;
        } else if (g_mostRecentDevice.getDeviceQueue != nullptr) {
            dispatch = g_mostRecentDevice;
        }
    }

    if (dispatch.getDeviceQueue == nullptr) {
        return;
    }

    dispatch.getDeviceQueue(device, queueFamilyIndex, queueIndex, queue);

    if (queue != nullptr && *queue != VK_NULL_HANDLE) {
        std::scoped_lock lock(g_mutex);
        g_queues[DispatchKey(*queue)] = dispatch;
        g_rawQueues[*queue] = dispatch;
        g_mostRecentDevice = dispatch;
    }
}

VKAPI_ATTR void VKAPI_CALL FrameForgeGetDeviceQueue2(
    VkDevice device,
    const VkDeviceQueueInfo2* queueInfo,
    VkQueue* queue)
{
    LogImportant("vkGetDeviceQueue2");
    DeviceDispatch dispatch;
    {
        std::scoped_lock lock(g_mutex);
        auto it = g_devices.find(DispatchKey(device));
        if (it != g_devices.end()) {
            dispatch = it->second;
        } else if (g_mostRecentDevice.getDeviceQueue2 != nullptr) {
            dispatch = g_mostRecentDevice;
        }
    }

    if (dispatch.getDeviceQueue2 == nullptr) {
        return;
    }

    dispatch.getDeviceQueue2(device, queueInfo, queue);

    if (queue != nullptr && *queue != VK_NULL_HANDLE) {
        std::scoped_lock lock(g_mutex);
        g_queues[DispatchKey(*queue)] = dispatch;
        g_rawQueues[*queue] = dispatch;
        g_mostRecentDevice = dispatch;
    }
}

VKAPI_ATTR void VKAPI_CALL FrameForgeGetPhysicalDeviceProperties(
    VkPhysicalDevice physicalDevice,
    VkPhysicalDeviceProperties* properties)
{
    InstanceDispatch dispatch;
    {
        std::scoped_lock lock(g_mutex);
        auto it = g_instances.find(DispatchKey(physicalDevice));
        if (it != g_instances.end()) {
            dispatch = it->second;
        } else if (g_mostRecentInstance.getPhysicalDeviceProperties != nullptr) {
            dispatch = g_mostRecentInstance;
        }
    }

    if (dispatch.getPhysicalDeviceProperties == nullptr) {
        return;
    }

    dispatch.getPhysicalDeviceProperties(physicalDevice, properties);
    if (properties != nullptr) {
        Diagnostics::Instance().RecordPhysicalDevice(*properties);
    }
}

VKAPI_ATTR void VKAPI_CALL FrameForgeGetPhysicalDeviceProperties2(
    VkPhysicalDevice physicalDevice,
    VkPhysicalDeviceProperties2* properties)
{
    InstanceDispatch dispatch;
    {
        std::scoped_lock lock(g_mutex);
        auto it = g_instances.find(DispatchKey(physicalDevice));
        if (it != g_instances.end()) {
            dispatch = it->second;
        } else if (g_mostRecentInstance.getPhysicalDeviceProperties2 != nullptr ||
            g_mostRecentInstance.getPhysicalDeviceProperties != nullptr) {
            dispatch = g_mostRecentInstance;
        }
    }

    if (dispatch.getPhysicalDeviceProperties2 == nullptr) {
        if (dispatch.getPhysicalDeviceProperties != nullptr && properties != nullptr) {
            dispatch.getPhysicalDeviceProperties(physicalDevice, &properties->properties);
            Diagnostics::Instance().RecordPhysicalDevice(properties->properties);
        }
        return;
    }

    dispatch.getPhysicalDeviceProperties2(physicalDevice, properties);
    if (properties != nullptr) {
        Diagnostics::Instance().RecordPhysicalDevice(properties->properties);
    }
}

VKAPI_ATTR VkResult VKAPI_CALL FrameForgeCreateSwapchainKHR(
    VkDevice device,
    const VkSwapchainCreateInfoKHR* createInfo,
    const VkAllocationCallbacks* allocator,
    VkSwapchainKHR* swapchain)
{
    DeviceDispatch dispatch;
    {
        std::scoped_lock lock(g_mutex);
        auto it = g_devices.find(DispatchKey(device));
        if (it != g_devices.end()) {
            dispatch = it->second;
        } else if (g_mostRecentDevice.createSwapchain != nullptr) {
            dispatch = g_mostRecentDevice;
        }
    }

    if (dispatch.createSwapchain == nullptr) {
        return VK_ERROR_INITIALIZATION_FAILED;
    }

    VkResult result = dispatch.createSwapchain(device, createInfo, allocator, swapchain);
    if (result == VK_SUCCESS && createInfo != nullptr && swapchain != nullptr) {
        Diagnostics::Instance().RecordSwapchain(*swapchain, *createInfo);
    }
    return result;
}

VKAPI_ATTR VkResult VKAPI_CALL FrameForgeQueuePresentKHR(
    VkQueue queue,
    const VkPresentInfoKHR* presentInfo)
{
    DeviceDispatch dispatch;
    bool foundByRawHandle = false;
    bool foundByDispatchKey = false;
    bool usedFallback = false;
    {
        std::scoped_lock lock(g_mutex);
        auto rawIt = g_rawQueues.find(queue);
        if (rawIt != g_rawQueues.end()) {
            dispatch = rawIt->second;
            foundByRawHandle = true;
        } else {
            auto it = g_queues.find(DispatchKey(queue));
            if (it != g_queues.end()) {
                dispatch = it->second;
                foundByDispatchKey = true;
            } else if (g_mostRecentDevice.queuePresent != nullptr) {
                dispatch = g_mostRecentDevice;
                usedFallback = true;
            }
        }
    }

    if (dispatch.queuePresent == nullptr) {
        LogImportant("vkQueuePresentKHR: missing next dispatch; returning VK_SUCCESS to avoid disrupting app");
        return VK_SUCCESS;
    }

    if (g_config.enabled && g_config.logLevel >= 2) {
        Diagnostics::Instance().Log(
            std::string("vkQueuePresentKHR dispatch raw=") +
            (foundByRawHandle ? "yes" : "no") +
            " dispatch_key=" +
            (foundByDispatchKey ? "yes" : "no") +
            " fallback=" +
            (usedFallback ? "yes" : "no"));
    }

    const bool summaryLog = g_config.enabled && g_config.logLevel >= 1;
    const bool perFrameLog = g_config.enabled && g_config.logLevel >= 2;
    PresentTracker::BeforePresent(queue, presentInfo, perFrameLog);
    VkResult result = dispatch.queuePresent(queue, presentInfo);
    PresentTracker::AfterPresent(queue, presentInfo, result, summaryLog, perFrameLog);
    return result;
}

PFN_vkVoidFunction GetGlobalProc(const char* name)
{
    if (name == nullptr) {
        return nullptr;
    }
    if (std::strcmp(name, "vkEnumerateInstanceLayerProperties") == 0) {
        return reinterpret_cast<PFN_vkVoidFunction>(vkEnumerateInstanceLayerProperties);
    }
    if (std::strcmp(name, "vkEnumerateDeviceLayerProperties") == 0) {
        return reinterpret_cast<PFN_vkVoidFunction>(vkEnumerateDeviceLayerProperties);
    }
    if (std::strcmp(name, "vkCreateInstance") == 0) {
        return reinterpret_cast<PFN_vkVoidFunction>(FrameForgeCreateInstance);
    }
    return nullptr;
}

PFN_vkVoidFunction GetInstanceProc(VkInstance instance, const char* name)
{
    LogLookup("instance function", name);
    LogImportantLookup(name);
    if (name == nullptr) {
        return nullptr;
    }
    if (std::strcmp(name, "vkGetInstanceProcAddr") == 0) {
        return reinterpret_cast<PFN_vkVoidFunction>(vkGetInstanceProcAddr);
    }
    if (std::strcmp(name, "vkEnumerateInstanceLayerProperties") == 0) {
        return reinterpret_cast<PFN_vkVoidFunction>(vkEnumerateInstanceLayerProperties);
    }
    if (std::strcmp(name, "vkEnumerateDeviceLayerProperties") == 0) {
        return reinterpret_cast<PFN_vkVoidFunction>(vkEnumerateDeviceLayerProperties);
    }
    if (std::strcmp(name, "vkCreateInstance") == 0) {
        return reinterpret_cast<PFN_vkVoidFunction>(FrameForgeCreateInstance);
    }
    if (std::strcmp(name, "vkDestroyInstance") == 0) {
        return reinterpret_cast<PFN_vkVoidFunction>(FrameForgeDestroyInstance);
    }
    if (std::strcmp(name, "vkCreateDevice") == 0) {
        return reinterpret_cast<PFN_vkVoidFunction>(FrameForgeCreateDevice);
    }
    if (std::strcmp(name, "vkGetPhysicalDeviceProperties") == 0) {
        return reinterpret_cast<PFN_vkVoidFunction>(FrameForgeGetPhysicalDeviceProperties);
    }
    if (std::strcmp(name, "vkGetPhysicalDeviceProperties2") == 0) {
        return reinterpret_cast<PFN_vkVoidFunction>(FrameForgeGetPhysicalDeviceProperties2);
    }
    if (std::strcmp(name, "vkGetPhysicalDeviceProperties2KHR") == 0) {
        return reinterpret_cast<PFN_vkVoidFunction>(FrameForgeGetPhysicalDeviceProperties2);
    }
    if (std::strcmp(name, "vkCreateSwapchainKHR") == 0) {
        return reinterpret_cast<PFN_vkVoidFunction>(FrameForgeCreateSwapchainKHR);
    }
    if (std::strcmp(name, "vkQueuePresentKHR") == 0) {
        return reinterpret_cast<PFN_vkVoidFunction>(FrameForgeQueuePresentKHR);
    }

    if (instance == VK_NULL_HANDLE) {
        return GetGlobalProc(name);
    }

    std::scoped_lock lock(g_mutex);
    auto it = g_instances.find(DispatchKey(instance));
    if (it == g_instances.end() || it->second.getInstanceProcAddr == nullptr) {
        return nullptr;
    }
    return it->second.getInstanceProcAddr(instance, name);
}

PFN_vkVoidFunction GetDeviceProc(VkDevice device, const char* name)
{
    LogLookup("device function", name);
    LogImportantLookup(name);
    if (name == nullptr) {
        return nullptr;
    }
    if (std::strcmp(name, "vkGetDeviceProcAddr") == 0) {
        return reinterpret_cast<PFN_vkVoidFunction>(vkGetDeviceProcAddr);
    }
    if (std::strcmp(name, "vkDestroyDevice") == 0) {
        return reinterpret_cast<PFN_vkVoidFunction>(FrameForgeDestroyDevice);
    }
    if (std::strcmp(name, "vkGetDeviceQueue") == 0) {
        return reinterpret_cast<PFN_vkVoidFunction>(FrameForgeGetDeviceQueue);
    }
    if (std::strcmp(name, "vkGetDeviceQueue2") == 0) {
        return reinterpret_cast<PFN_vkVoidFunction>(FrameForgeGetDeviceQueue2);
    }
    if (std::strcmp(name, "vkCreateSwapchainKHR") == 0) {
        return reinterpret_cast<PFN_vkVoidFunction>(FrameForgeCreateSwapchainKHR);
    }
    if (std::strcmp(name, "vkQueuePresentKHR") == 0) {
        return reinterpret_cast<PFN_vkVoidFunction>(FrameForgeQueuePresentKHR);
    }

    if (device == VK_NULL_HANDLE) {
        return nullptr;
    }

    std::scoped_lock lock(g_mutex);
    auto it = g_devices.find(DispatchKey(device));
    if (it == g_devices.end() || it->second.getDeviceProcAddr == nullptr) {
        return nullptr;
    }
    return it->second.getDeviceProcAddr(device, name);
}

} // namespace

extern "C" {

VKAPI_ATTR VkResult VKAPI_CALL vkEnumerateInstanceLayerProperties(
    uint32_t* propertyCount,
    VkLayerProperties* properties)
{
    if (propertyCount == nullptr) {
        return VK_ERROR_INITIALIZATION_FAILED;
    }

    if (properties == nullptr) {
        *propertyCount = 1;
        return VK_SUCCESS;
    }

    if (*propertyCount < 1) {
        return VK_INCOMPLETE;
    }

    std::memset(properties, 0, sizeof(VkLayerProperties));
    std::strncpy(properties[0].layerName, kLayerName, VK_MAX_EXTENSION_NAME_SIZE - 1);
    properties[0].specVersion = VK_API_VERSION_1_3;
    properties[0].implementationVersion = 1;
    std::strncpy(properties[0].description, kLayerDescription, VK_MAX_DESCRIPTION_SIZE - 1);
    *propertyCount = 1;
    return VK_SUCCESS;
}

VKAPI_ATTR VkResult VKAPI_CALL vkEnumerateDeviceLayerProperties(
    VkPhysicalDevice,
    uint32_t* propertyCount,
    VkLayerProperties* properties)
{
    return vkEnumerateInstanceLayerProperties(propertyCount, properties);
}

VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL vkGetInstanceProcAddr(VkInstance instance, const char* name)
{
    return GetInstanceProc(instance, name);
}

VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL vkGetDeviceProcAddr(VkDevice device, const char* name)
{
    return GetDeviceProc(device, name);
}

VKAPI_ATTR VkResult VKAPI_CALL vkNegotiateLoaderLayerInterfaceVersion(
    VkNegotiateLayerInterface* version)
{
    if (version == nullptr || version->sType != LAYER_NEGOTIATE_INTERFACE_STRUCT) {
        return VK_ERROR_INITIALIZATION_FAILED;
    }

    version->loaderLayerInterfaceVersion = version->loaderLayerInterfaceVersion < 2
        ? version->loaderLayerInterfaceVersion
        : 2;
    version->pfnGetInstanceProcAddr = vkGetInstanceProcAddr;
    version->pfnGetDeviceProcAddr = vkGetDeviceProcAddr;
    version->pfnGetPhysicalDeviceProcAddr = nullptr;
    return VK_SUCCESS;
}

} // extern "C"
