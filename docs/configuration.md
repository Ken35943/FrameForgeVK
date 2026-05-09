# Configuration

FrameForgeVK uses a small JSON config file for diagnostics settings. The default path is:

```text
frameforge_vk_config.json
```

Generate the default file:

```bash
./build/frameforge-vk-cli write-default-config
```

Supported fields:

```text
enabled
  Enables or disables diagnostics recording. Vulkan pass-through remains active.

log_level
  0 = no logs
  1 = lifecycle logs and summary logs
  2 = verbose function lookups and per-frame present logs

report_path
  Output path for the JSON diagnostics report.

summary_interval_ms
  Interval for aggregated per-swapchain summary logs.

app_name_filter
  Optional substring match against the process name. Empty means all apps.

max_samples_per_swapchain
  Maximum retained frame-time samples per swapchain.
```

Environment variables override config file values:

```text
FRAMEFORGE_VK_CONFIG
FRAMEFORGE_VK_LOG
FRAMEFORGE_VK_REPORT
```

The config system affects diagnostics only. It does not enable frame generation, image modification, or present pacing changes.

## Validation Checklist

```bash
FRAMEFORGE_VK_LOG=0 ./scripts/run_vkcube_layer.sh --c 120
FRAMEFORGE_VK_LOG=1 ./scripts/run_vkcube_layer.sh --c 240
FRAMEFORGE_VK_LOG=2 ./scripts/run_vkcube_layer.sh --c 30
FRAMEFORGE_VK_REPORT=/tmp/frameforge_vk_custom_report.json ./scripts/run_vkcube_layer.sh --c 120
```

To test `app_name_filter`, set it to `vkcube` for a matching run, then set it to a non-matching value. In both cases the app should run; only diagnostics recording should change.
