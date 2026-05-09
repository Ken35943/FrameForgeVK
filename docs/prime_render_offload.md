# PRIME Render Offload Testing

FrameForgeVK can be tested on hybrid Intel/NVIDIA systems without changing its no-op behavior.

Integrated path:

```bash
./scripts/run_vkcube_intel_layer.sh --c 240
```

NVIDIA offload path:

```bash
__NV_PRIME_RENDER_OFFLOAD=1 __GLX_VENDOR_LIBRARY_NAME=nvidia ./scripts/run_vkcube_layer.sh --c 240
```

Shortcut:

```bash
./scripts/run_vkcube_nvidia_layer.sh --c 240
```

After each run, inspect `frameforge_vk_report.json`:

```text
physical_devices[].name
physical_devices[].vendor_id
physical_devices[].device_id
physical_devices[].device_type
physical_devices[].vulkan_api_version
swapchains[].metadata
```

This confirms which Vulkan device path was observed. The layer still only records metadata and present timing; it does not modify swapchain images or presentation timing.
