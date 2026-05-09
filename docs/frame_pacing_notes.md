# Frame Pacing Notes

Current metric model:

```text
record timestamp after each vkQueuePresentKHR returns
calculate delta from the previous present for the same swapchain
track stats per swapchain and in aggregate
average frame time = mean(delta)
present FPS = 1000 / average_ms
min/max frame time = extrema(delta)
p95 frame time = 95th percentile delta
jitter = population standard deviation of deltas
result buckets = VK_SUCCESS, VK_SUBOPTIMAL_KHR, VK_ERROR_OUT_OF_DATE_KHR, other errors
```

This is a diagnostic approximation, not a full frame pacing solution.

Current reporting:

```text
FRAMEFORGE_VK_LOG=1 emits one summary per swapchain at summary_interval_ms
FRAMEFORGE_VK_LOG=2 emits per-frame present details
frameforge_vk_report.json is written on process exit
report_path can be changed in config or with FRAMEFORGE_VK_REPORT
```

Future metrics:

```text
queue-family counters
benchmark CSV export
optional on-screen or external UI display
histograms for frame-time buckets
```

Research rule:

```text
Measure first. Do not alter present timing until diagnostics are accurate.
```
