# FrameForgeVK

FrameForgeVK is the clean-room Linux/Vulkan research path for FrameForge.

It is separate from `FrameForgeNative`, which remains the Windows DirectX path.

FrameForgeVK does not clone Lossless Scaling, use proprietary code/shaders/assets/algorithms, use `Lossless.dll`, perform frame generation, or modify presented frames. The current layer is a no-op diagnostic Vulkan layer.

## Current Scope

Implemented:

```text
C++/CMake project
Vulkan layer shared library skeleton
explicit layer manifest template
implicit layer manifest template for future research
level-controlled vkGetInstanceProcAddr/vkGetDeviceProcAddr logging
vkQueuePresentKHR timing diagnostics without frame modification
config parser placeholder
CLI validate/benchmark stubs
per-swapchain present FPS, frame-time, p95, jitter, and result counters
one-second summary logging
JSON diagnostics export on process exit
```

Not implemented:

```text
frame generation
swapchain image modification
optical flow
upscaling shaders
proprietary algorithms
```

## Build on Linux

Dependencies on Debian/Kali-style systems:

```bash
sudo apt update
sudo apt install -y build-essential cmake vulkan-headers vulkan-validationlayers libvulkan-dev
```

Build:

```bash
cd /home/ken/FrameForgeVK
cmake -S . -B build
cmake --build build -j
```

## Run CLI

```bash
./build/frameforge-vk-cli validate
./build/frameforge-vk-cli benchmark
```

## Use as an Explicit Vulkan Layer

After building, edit `manifests/frameforge_vk_layer.explicit.json` if needed so `library_path` points to the built shared library.

Example from the project directory:

```bash
VK_LAYER_PATH=/home/ken/FrameForgeVK/manifests \
VK_INSTANCE_LAYERS=VK_LAYER_FRAMEFORGE_diagnostics \
FRAMEFORGE_VK_LOG=1 \
vulkaninfo
```

`FRAMEFORGE_VK_LOG=1` logs important lifecycle events and one aggregated present summary per second. `FRAMEFORGE_VK_LOG=2` also logs verbose function lookups and per-frame present details.

The layer writes `frameforge_vk_report.json` in the current working directory when the process exits after observing presents. It does not modify frames, alter swapchain images, or delay presentation.

## Test Helpers

```bash
./scripts/run_vulkaninfo_layer.sh
./scripts/run_vkcube_layer.sh
./scripts/clean_logs.sh
```

The helper scripts run from the project root and set `VK_LAYER_PATH`, `VK_INSTANCE_LAYERS`, and a default `FRAMEFORGE_VK_LOG=1`. Override the log level like this:

```bash
FRAMEFORGE_VK_LOG=2 ./scripts/run_vkcube_layer.sh
```
