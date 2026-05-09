# FrameForgeVK Architecture

FrameForgeVK is the Linux/Vulkan research branch for FrameForge. It is separate from the Windows DirectX path in `FrameForgeNative`.

## Components

```text
src/layer/
  Vulkan layer entry points and dispatch chaining.

src/config/
  JSON config loader with environment overrides.

src/diagnostics/
  Logging, per-swapchain present statistics, result counters, and JSON report export.

src/pipeline/
  PresentTracker. Current phase observes present calls only.

src/cli/
  CLI entry point for validation and synthetic benchmark commands.
```

## Current Dataflow

```text
Vulkan app
  -> Vulkan loader
  -> FrameForgeVK layer
  -> next layer/driver
  -> vkQueuePresentKHR
  -> FrameForgeVK forwards present unchanged
  -> FrameForgeVK records timing and VkResult after the call returns
  -> next layer/driver presents unchanged
```

## Diagnostics Model

```text
FRAMEFORGE_VK_LOG=0
  no diagnostic logging

FRAMEFORGE_VK_LOG=1
  lifecycle logs
  important WSI lookup logs
  one-second aggregated present summaries

FRAMEFORGE_VK_LOG=2
  all level 1 logs
  verbose function lookup logs
  per-frame vkQueuePresentKHR details
```

On process exit the diagnostics singleton writes `frameforge_vk_report.json` with aggregate and per-swapchain stats.

## Configuration Flow

```text
default values
  -> frameforge_vk_config.json, or FRAMEFORGE_VK_CONFIG path
  -> FRAMEFORGE_VK_LOG override
  -> FRAMEFORGE_VK_REPORT override
  -> app_name_filter check
```

If `enabled` is false, or `app_name_filter` does not match the process name, diagnostics recording is disabled. The layer still resolves and forwards Vulkan calls normally.

## Non-Goals In This Branch

```text
DirectX
Windows Graphics Capture
Lossless.dll integration
frame generation
swapchain image modification
```
