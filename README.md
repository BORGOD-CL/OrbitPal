# Agent Dial · ESP32-S3

微雪 **ESP32-S3-Touch-AMOLED-1.75C** 桌面助手。一个代码库生成 Codex 和 Qoder 两个独立固件。每次只运行一个版本，换平台需重刷应用并切换 Mac 桥接参数。

![Codex 演示首页](docs/home.png) ![Qoder 演示首页](docs/qoder.png)

以上为模拟器数据。分享版使用 Orbit 示例角色和虚拟昵称，保留主题槽位、动画帧布局和交互。仓库不含礼物版原图、录音、设备镜像或个人配置。

| 想做什么 | 从哪里开始 |
|---|---|
| 首次上手 | 下方本地测试和双固件构建 |
| 接线、供电、分区、换板 | [硬件与配置](docs/BOARD.md) |
| 调语音、任务、主题、滑动 | [开发手册与排障](docs/ENGINEERING.md) |
| 查 RTC 证据和断电边界 | [离线计时、实测记录与后续计划](docs/OFFLINE-0.13.md) |
| 改代码、验收、回退 | [协作规范](CONTRIBUTING.md) · [版本记录](CHANGELOG.md) |

## 不接开发板也能跑

推荐 macOS、Python 3.12、Clang、PlatformIO Core 6、CMake、Ninja、SDL2。以下命令从仓库根目录执行。首次拉取依赖需要网络。

```bash
python3 -m venv .venv
source .venv/bin/activate
python -m pip install -r bridge/requirements.txt platformio
bash test-local.sh
python scripts/demo_assets.py
pio pkg install -d firmware -e watch
bash scripts/test_sim.sh
```

示例包只需生成一次，已有文件会拒绝覆盖。模拟器对两个版本分别测试截断包和正常滑动，截图在 build/screens-OFF（Qoder）和 build/screens-ON（Codex）。模拟时钟与任务均为固定样本。

## 构建和连接

```bash
pio run -d firmware -e watch -e codex
# 设备已经运行对应固件时，二选一启动
bash bridge/start-mac.sh codex
# bash bridge/start-mac.sh qoder
```

产物在 firmware/.pio/build/ 下各环境的 firmware.bin。上面的构建不会烧录。桥接脚本会安装 Python 依赖并编译 Swift 工具，语音降级可能下载模型。一次只让一个进程占用串口。首次适配请先读[数据与授权边界](docs/ENGINEERING.md)。

## 操作

默认英文，可切中文。左右滑查看今日概览、主页、Agent 任务和日历天气。长按主页选主题，上滑看消息，下滑进设置，设置列表到底后再上滑退出。双击倒计时触发烟花和昵称。按住 BOOT 说话，短按 PWR 息屏。跨入 2027 年后切换节日倒计时。杭州天气按日期缓存七天，过期日期不复用。

本仓库按私有协作管理。第三方授权见 [NOTICE](firmware/NOTICE)、[Apache 2.0](firmware/LICENSE-APACHE)、[OFL](firmware/OFL.txt) 和 stb 源文件内声明。未为整个项目授予公开再分发许可。
