#!/usr/bin/env bash
# 一键重建并运行 P0 表盘模拟器，产出 data/screenshots/p0_<state>.png ×5
set -euo pipefail
cd "$(dirname "$0")/.."   # 项目根（截图输出路径相对项目根）
cmake -S sim -B sim/build
cmake --build sim/build -j8
mkdir -p data/screenshots
./sim/build/qw_sim