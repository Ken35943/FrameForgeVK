# Clean-Room Boundaries

FrameForgeVK is an original Linux/Vulkan research path.

Allowed high-level concepts:

```text
Vulkan layer structure
function lookup and dispatch-table concepts
swapchain/present timing observation
profile/config separation
CLI/UI separation
benchmark mode
C++/CMake organization
```

Forbidden:

```text
copying lsfg-vk source code
copying proprietary code, shaders, assets, resources, or algorithms
using Lossless.dll
implementing proprietary frame generation
modifying presented frames in this phase
DRM, Steam, license-check, anti-debugging, or binary patching work
```

Current implementation:

```text
no-op Vulkan layer
logs Vulkan function lookup
times vkQueuePresentKHR
passes presentation through unchanged
```

