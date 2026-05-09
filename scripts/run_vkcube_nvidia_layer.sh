#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"

cd "$ROOT_DIR"

__NV_PRIME_RENDER_OFFLOAD=1 \
__GLX_VENDOR_LIBRARY_NAME=nvidia \
VK_LAYER_PATH="$ROOT_DIR/manifests" \
VK_INSTANCE_LAYERS=VK_LAYER_FRAMEFORGE_diagnostics \
FRAMEFORGE_VK_LOG="${FRAMEFORGE_VK_LOG:-1}" \
vkcube "$@"
