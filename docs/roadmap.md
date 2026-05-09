# Roadmap

## Phase 0: Safe Layer Skeleton

Implemented:

```text
explicit/implicit manifest templates
Vulkan layer entry points
function lookup logging
vkQueuePresentKHR timing
present FPS and jitter counters
config placeholder
CLI validate and synthetic benchmark commands
```

## Phase 1: Robust Diagnostics

```text
per-swapchain present stats: implemented
one-second summary logging: implemented
JSON diagnostics export: implemented
helper run/cleanup scripts: implemented
JSON config file parser: implemented
environment overrides: implemented
CLI doctor/print-config/write-default-config: implemented
CLI self-test: implemented
GPU/device metadata: implemented
swapchain metadata: implemented
benchmark duration/options
named profiles
better logging controls
thread-safety review
loader compatibility testing
```

## Phase 2: Visualization and UX

```text
separate CLI and UI
profile editor
frame pacing report
capture-free benchmark mode
educational pipeline diagram
```

## Explicit Non-Goals

```text
frame generation
optical flow
proprietary algorithms
Lossless.dll usage
binary patching
DRM/license/Steam checks
```
