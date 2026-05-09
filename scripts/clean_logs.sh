#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"

rm -f "$ROOT_DIR"/frameforge_vk_report.json
rm -f "$ROOT_DIR"/*.log
