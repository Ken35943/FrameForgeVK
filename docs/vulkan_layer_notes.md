# Vulkan Layer Notes

FrameForgeVK implements a minimal layer skeleton:

```text
vkNegotiateLoaderLayerInterfaceVersion
vkGetInstanceProcAddr
vkGetDeviceProcAddr
vkCreateInstance
vkDestroyInstance
vkCreateDevice
vkDestroyDevice
vkGetPhysicalDeviceProperties
vkGetPhysicalDeviceProperties2
vkCreateSwapchainKHR
vkGetDeviceQueue
vkGetDeviceQueue2
vkQueuePresentKHR
```

## Dispatch

The layer stores next-layer function pointers discovered through loader-provided layer link info during instance and device creation.

It maps dispatchable object keys to small dispatch records:

```text
VkInstance -> InstanceDispatch
VkDevice   -> DeviceDispatch
VkQueue    -> DeviceDispatch
```

## Present Interception

Current behavior:

```text
call next vkQueuePresentKHR
record present timestamp and VkResult after the call returns
update per-swapchain counters
emit one-second summaries at FRAMEFORGE_VK_LOG=1
emit per-frame details only at FRAMEFORGE_VK_LOG=2
return original VkResult
```

No swapchain image is read, modified, delayed, replaced, or generated.

## Metadata Interception

The layer observes these calls only to copy metadata into the diagnostics report:

```text
vkGetPhysicalDeviceProperties
vkGetPhysicalDeviceProperties2
vkCreateSwapchainKHR
```

All calls are passed to the next layer/driver. `vkCreateSwapchainKHR` records creation parameters only after the next call returns `VK_SUCCESS`.

Tracked result buckets:

```text
VK_SUCCESS
VK_SUBOPTIMAL_KHR
VK_ERROR_OUT_OF_DATE_KHR
other negative VkResult values
```

## Layer Activation

Use explicit activation during research:

```bash
VK_LAYER_PATH=/home/ken/FrameForgeVK/manifests \
VK_INSTANCE_LAYERS=VK_LAYER_FRAMEFORGE_diagnostics \
FRAMEFORGE_VK_LOG=1 \
vulkaninfo
```

Use `FRAMEFORGE_VK_LOG=2` only for short verbose traces; it logs every present and every function lookup request.
