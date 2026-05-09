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
CLI validate/doctor/print-config/write-default-config/benchmark/self-test commands
per-swapchain present FPS, frame-time, p95, jitter, and result counters
GPU/device metadata and swapchain creation metadata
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
./build/frameforge-vk-cli doctor
./build/frameforge-vk-cli write-default-config
./build/frameforge-vk-cli print-config
./build/frameforge-vk-cli benchmark
./build/frameforge-vk-cli self-test
```

## Configuration

FrameForgeVK reads `frameforge_vk_config.json` from the current working directory by default. Generate one with:

```bash
./build/frameforge-vk-cli write-default-config
```

Supported fields:

```json
{
  "enabled": true,
  "log_level": 1,
  "report_path": "frameforge_vk_report.json",
  "summary_interval_ms": 1000,
  "app_name_filter": "",
  "max_samples_per_swapchain": 10000
}
```

Environment overrides:

```text
FRAMEFORGE_VK_CONFIG   path to a JSON config file
FRAMEFORGE_VK_LOG      overrides log_level with 0, 1, or 2
FRAMEFORGE_VK_REPORT   overrides report_path
```

`app_name_filter` disables diagnostics unless the current process name contains the configured substring. Vulkan calls are still passed through unchanged.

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
./scripts/run_vkcube_intel_layer.sh
./scripts/run_vkcube_nvidia_layer.sh
./scripts/clean_logs.sh
```

The helper scripts run from the project root and set `VK_LAYER_PATH`, `VK_INSTANCE_LAYERS`, and a default `FRAMEFORGE_VK_LOG=1`. Override the log level like this:

```bash
FRAMEFORGE_VK_LOG=2 ./scripts/run_vkcube_layer.sh
```

## PRIME Render Offload

On hybrid Intel/NVIDIA laptops, compare reports from the integrated and discrete paths:

```bash
./scripts/run_vkcube_intel_layer.sh --c 240
__NV_PRIME_RENDER_OFFLOAD=1 __GLX_VENDOR_LIBRARY_NAME=nvidia ./scripts/run_vkcube_layer.sh --c 240
./scripts/run_vkcube_nvidia_layer.sh --c 240
```

The JSON report includes `physical_devices` metadata so you can confirm which GPU path was used when the Vulkan stack exposes that data.

## Validation Checklist

```bash
FRAMEFORGE_VK_LOG=0 ./scripts/run_vkcube_layer.sh --c 120
FRAMEFORGE_VK_LOG=1 ./scripts/run_vkcube_layer.sh --c 240
FRAMEFORGE_VK_LOG=2 ./scripts/run_vkcube_layer.sh --c 30
FRAMEFORGE_VK_REPORT=/tmp/frameforge_vk_custom_report.json ./scripts/run_vkcube_layer.sh --c 120
```

For `app_name_filter`, set `"app_name_filter": "vkcube"` in `frameforge_vk_config.json` and rerun `./scripts/run_vkcube_layer.sh --c 120`; use a non-matching value to verify diagnostics are disabled while presentation still passes through.
