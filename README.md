<div align="center">

<img src="docs/orbitpal-cover.png" width="100%" alt="OrbitPal · 抬眼看进度，按住说一句。Qoder Desktop 中文主屏、Codex 终端主题小屏与板载录音声波">

**[下载 v1.1.0](https://github.com/BORGOD-CL/OrbitPal/releases/tag/v1.1.0)　·　[安装与回退](docs/INSTALL.md)　·　[常见问题 FAQ](docs/FAQ.md)　·　[按键与手势](#controls)　·　[交互指南](docs/FIELD.md)　·　[设计与架构](#design)　·　[运行模拟器](#start)**

[![Tests](https://github.com/BORGOD-CL/OrbitPal/actions/workflows/test.yml/badge.svg?branch=main)](https://github.com/BORGOD-CL/OrbitPal/actions/workflows/test.yml)
![Hardware](https://img.shields.io/badge/ESP32--S3-466%C3%97466-72dfc0?style=flat-square)
![UI](https://img.shields.io/badge/LVGL-9.2.2-67b7ff?style=flat-square)
![Status](https://img.shields.io/badge/access-public_reference-ffce55?style=flat-square)

</div>

**OrbitPal 把 Agent 的工作状态带到屏幕外。** 写代码时，瞥一眼外圈就知道任务还在跑。左滑查看并行会话，点一下就能盯住最关心的那一个。想补充需求？按住 BOOT 说话，松开后在 Mac 上核对文字，最后由你发送。

*An AMOLED desk companion for Codex and Qoder Desktop. Glance at progress, pin a session, or hold to dictate.*

### 从这里开始

| 你手上的设备 | 第一步 |
| --- | --- |
| 已预装 OrbitPal | [下载 Mac 应用](https://github.com/BORGOD-CL/OrbitPal/releases/download/v1.1.0/OrbitPal-Mac-1.1.0.zip) · Apple Silicon / macOS 26 · USB 连接 |
| 已有匹配分区和主题，想切换平台 | 选择 [Codex](https://github.com/BORGOD-CL/OrbitPal/releases/download/v1.1.0/OrbitPal-Codex-1.1.0.zip) 或 [Qoder Desktop](https://github.com/BORGOD-CL/OrbitPal/releases/download/v1.1.0/OrbitPal-Qoder-Desktop-1.1.0.zip) 应用分区升级包，按[安装手册](docs/INSTALL.md)操作 |
| 新买的微雪 ESP32-S3-Touch-AMOLED-1.75C | 先读[硬件与分区说明](docs/BOARD.md)，升级包不能直接初始化空白板 |
| 还没有开发板 | [在电脑上运行 LVGL 模拟器](#start)，查看两套固件的中英文界面 |

> [!IMPORTANT]
> **v1.1.0 Mac 应用要求 Apple Silicon 和 macOS 26.0 起。** macOS 14.0 的兼容测试尚未通过。遇到 USB / Offline 反复切换或 Check bridge or settings，请看[系统要求与连接排查](docs/INSTALL.md#mac-compat)。
>
> Mac 应用采用临时签名，未经公证。升级后可能需要重新授权辅助功能。Codex 的交互选项与权限审批属于不同事件，权限审批提醒需另配 Hook，请以电脑端为准。详见[版本说明](docs/RELEASE.md)。

<a id="experience"></a>

<a id="controls"></a>

## 按键与手势

**屏幕正对你，USB-C 接口朝下。** 右上方约 2 点钟是 PWR，右下方约 4 点钟是 BOOT。[微雪原理图与按键布局（第 2 页）](https://files.waveshare.com/wiki/ESP32-S3-Touch-AMOLED-1.75C/ESP32-S3-Touch-AMOLED-1.75C-schematic.pdf#page=2)

![右上 PWR 短按息屏或唤醒，录音时短按取消。右下 BOOT 短按回主页，按住说话，松开转写。](docs/orbit-keymap.png)

录音前先点进 Mac 输入框，按住 BOOT 约 0.45 秒，看到计时再说话。松开后由你核对并发送。

![主页右滑看今日概览，左滑看任务，再左滑看日历天气。上滑看消息，下滑进设置。轻点角色待机，长按约一秒换角色。](docs/orbit-gestures.png)

**找不到回去的路？** 短按 BOOT 回主页。消息页下滑返回。设置页中间可以滚动列表，想退出时从屏幕底部向上滑。

试试轻点任务卡关注会话，或在日历页轻点天气查看预报、双击倒计时看烟花。[完整操作表](docs/FIELD.md)

## 按住说话，松手核对

备忘录能听写，设备却显示「转写错误」？先做[一分钟语音自检](docs/FAQ.md#speech)，查看退出码 2、127 和模型下载问题。

下图和封面均取自 LVGL 模拟器，使用示例任务、天气与昵称。录音通过 USB 或已配对的蓝牙传到 Mac 本地转写。自动填入不可用时，可从剪贴板粘贴。

| 按住 BOOT · 录音 | 松手 · 本地转写 | 核对草稿 | Qoder Desktop |
|:---:|:---:|:---:|:---:|
| ![](docs/en_voice.png) | ![](docs/en_transcribe.png) | ![](docs/zh_draft.png) | ![](docs/qoder-tasks.png) |

| 冷启动校时 | 带日期的缓存 | 专属寄语 |
|:---:|:---:|:---:|
| ![校时](docs/zh_cold.png) | ![历史天气](docs/en_cold_cache.png) | ![寄语示意](docs/zh_wish.png) |

[按设备配置寄语和城市](docs/GIFTS.md) · 默认显示会话短标题，共享环境可启用匿名编号。

v1.1 支持无线状态和按住说话，蓝牙默认关闭。[首次配对与 USB 回切](docs/INSTALL.md#v11-蓝牙配对与回切) · [Qoder Desktop 事件与回退](docs/INSTALL.md)

菜单栏打开 **OrbitPal → 设置…**，调节亮度、声音和角色，试听四种事件音效，搜索城市并同步七日天气。设备端改动也会回传 Mac。

## 01　四个页面，一次只回答一个问题

| 今日概览 | 主页 | Agent 任务 | 日历与天气 |
|:---:|:---:|:---:|:---:|
| ![今天完成多少](docs/zh_today.png) | ![Codex 主题首页](docs/codex-home.png) | ![几个任务在执行](docs/en_tasks.png) | ![天气与节日](docs/zh_week0.png) |
| 今天完成多少 | 现在什么状态 | 还有几个在跑 | 离下个节日多久 |

左右滑动在四页间循环。主页上滑看消息，下滑进设置。轻点设置页底部按钮或从底部上滑返回。默认英文，支持中文。

**角色跟着你选的主页走。** Qoder Desktop 默认使用 Q 达鸭，Codex 默认使用专属主题。长按主页选择其他 Agent。切换信息页会保留角色，下次启动沿用已保存的选择。

<p align="center">
<img src="docs/en_s4r1.png" width="13%" alt="大富翁">
<img src="docs/en_s4r2.png" width="13%" alt="蔡小包">
<img src="docs/en_s4r3.png" width="13%" alt="娜美">
<img src="docs/en_s4r4.png" width="13%" alt="BSI-曦">
<img src="docs/en_s4r5.png" width="13%" alt="预小助">
<img src="docs/en_s4r6.png" width="13%" alt="章小鱼">
<img src="docs/en_s4r7.png" width="13%" alt="flops">
</p>

<img align="right" src="docs/en_party14.png" width="168" alt="烟花与示例昵称">

**一个藏在日期里的彩蛋**

双击倒计时，烟花会沿圆屏升起，昵称依次滚动。公开版本只带 Demo 昵称。跨过元旦后，日历会继续倒数到春节等假期。

天气默认杭州，联机一次缓存七天。离线时按日期查找，过期后提示更新。

<br clear="all">

### 双平台任务中心

<p align="center">
<img src="docs/zh_tasks.png" width="31%" alt="并行任务与各自用时">
<img src="docs/en_pinned.png" width="31%" alt="关注 Desktop 会话">
<img src="docs/zh_finished.png" width="31%" alt="主页完成提醒">
</p>

主页左滑，一屏查看三个会话。轻点任务卡，回到主页就能看到关注的会话和计时。点 More 循环翻页，主页上滑查看最近四条更新。示例图里的短名称来自模拟数据。v1.1.0 默认显示会话标题，支持匿名编号。[标题隐私与任务计时](docs/ENGINEERING.md#tasks)

### 桌面模式与声音

<p align="center">
<img src="docs/zh_settings.png" width="31%" alt="独立的 USB 与电池常亮开关">
<img src="docs/zh_sounds.png" width="31%" alt="声音与夜间静音设置">
<img src="docs/en_sounds.png" width="31%" alt="English sound preferences">
</p>

USB 供电默认常亮，电池常亮可单独开启。完成是上行双音，等待确认是有停顿的同音，失败是下行三音。默认夜间静音。等待确认需额外配置 Hook。[查看声音设置及接入条件](docs/ENGINEERING.md#desktop)

<a id="design"></a>
## 02　从桌面会话到一圈状态灯

圆屏中央留给时间和角色，外圈表示状态，底部只放连接方式、完成数和分页位置。颜色之外保留文字，离线、待机和任务运行时都能直接读懂。

```mermaid
flowchart LR
  subgraph Host["Mac · 会话与输入"]
    A["Codex / Qoder"] --> B["Python 桥接"]
    W["七日天气"] --> B
    D["本地转写草稿"] --> E["用户确认"]
  end
  subgraph Board["ESP32-S3 · 显示与交互"]
    F["帧解析"] --> G["LVGL 页面"]
    H["时钟 · 电量 · 触摸"] --> G
    M["BOOT + ES7210"]
  end
  B -->|USB CDC| F
  M -->|CDC 录音| D
  S["SDL 模拟数据"] -.-> G
```

| 设计选择 | 主要取舍 | 阅读入口 |
|---|---|---|
| 两个固件，共用 UI | 编译时选择平台，换平台要重刷应用 | [构建配置](firmware/platformio.ini) |
| USB CDC | 松开 BOOT 后传输录音，在 Mac 上转写 | [录音](firmware/src/voice.cpp) · [Mac 桥接](bridge/talk.py) |
| 主题单独分区 | 头像常驻，动画复用缓冲，升级应用可保留资源 | [加载器](firmware/src/assets_pack.cpp) · [主题表](firmware/src/theme.cpp) |
| 电池走时 | 浅睡保留时钟，完全失电后需校时，长时漂移待测 | [原理图与 RTC 调查](docs/OFFLINE-0.13.md) |

<a id="start"></a>
## 03　先跑模拟器


推荐 macOS、Python 3.12、Clang、PlatformIO Core 6、CMake、Ninja、SDL2。以下命令从仓库根目录执行。首次拉取依赖需要网络。

```bash
python3 -m venv .venv
source .venv/bin/activate
python -m pip install -r bridge/requirements.txt platformio
bash test-local.sh
python scripts/prepare_assets.py
pio pkg install -d firmware -e watch
bash scripts/test_sim.sh
```

脚本校验内置主题包的 SHA-256，遇到不同的本地资源会停止。模拟器对两个版本分别测试截断包和正常滑动，截图在 build/screens-OFF（Qoder）和 build/screens-ON（Codex）。模拟时钟与任务均为固定样本。

## 04　构建和连接

```bash
pio run -d firmware -e watch -e codex
# 设备已经运行对应固件时，二选一启动
bash bridge/start-mac.sh codex --codex-hooks
# bash bridge/start-mac.sh qoder
```

产物在 firmware/.pio/build/ 下各环境的 firmware.bin。上面的构建不会烧录。桥接脚本会安装 Python 依赖并编译 Swift 工具，语音降级可能下载模型。一次只让一个进程占用串口。首次适配请先读[数据与授权边界](docs/ENGINEERING.md)。

[Qoder 事件合并、今日统计与语音仅复制模式](docs/ENGINEERING.md#qoder-多会话与语音输入)

## 05　离开数据线 · v1.1

| 使用场景 | USB | 蓝牙 |
| --- | :---: | :---: |
| 状态提醒与按住说话 | ✓ | ✓ |
| 完整会话标题、七日天气同步 | ✓ | — |
| 设置、首次配对与关闭蓝牙 | ✓ | — |

配对后，接线优先使用 USB，拔线自动尝试恢复蓝牙。设备上的语音经 Mac 本地转写，发送前由你确认。当前 Mac 构建使用临时签名，尚未公证。

## 06　开发者地图

**[阶段复盘](docs/RETROSPECTIVE.md)　·　[开发计划与验收清单](TODO.md)**

当前稳定版为 v1.1.0。下一轮优先验证 Mac 桥接启动、USB 与蓝牙切换、旧系统语音输入。

- **想换板**　先看[引脚和分区](docs/BOARD.md)。1.75C 与非 C 版的时钟配置需要分别核对。
- **想接入其他 Agent**　从[主机数据帧](bridge/watch_usb.py)和[设备解析器](firmware/src/frame_parse.cpp)开始。先用匿名测试夹具验证多会话，再接真实事件。
- **想调试音频**　[开发手册](docs/ENGINEERING.md)记录了 ES7210 每 16 帧丢 14 帧的排查过程，以及为何应先回听原始录音。
- **想跟踪进度**　[版本记录](CHANGELOG.md) · [协作规范](CONTRIBUTING.md) · [问题反馈](https://github.com/BORGOD-CL/OrbitPal/issues)

两个版本分别通过 48 次模拟滑动回归。语音音质和真实客户端会话仍需实机验收。详见[听写与提示音](docs/ENGINEERING.md#desktop)。模拟结果不能推算实际续航。

---

**公开供参考，暂未授予开源许可。** 角色美术、品牌与第三方组件按各自权利范围处理。详见[使用说明](RIGHTS.md)。
