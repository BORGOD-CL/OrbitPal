# OrbitPal 1.0.0 · 安装与回退

适用于微雪 ESP32-S3-Touch-AMOLED-1.75C、Apple Silicon Mac 和 macOS 26。项目公开供参考，使用范围见 RIGHTS.md。

## 先选对文件

| 你手里的设备 | 需要的文件 |
|---|---|
| 已烧录，准备首次连接 | 只装 Mac 应用。下滑查固件平台，菜单选同名平台 |
| 已有匹配分区和主题，需要升级或换平台 | Codex 或 Qoder Desktop 固件二选一，再装同版 Mac 应用 |
| 空白板或其他固件 | 先读源码中的 docs/BOARD.md，确认引导、启动数据、分区和主题资源。不要使用单应用升级包初始化 |
| 开发者 | Source 包包含源码、主题、构建说明与测试 |

## 首次使用

1. 校验下载包。退出旧应用及命令行桥接，保留已验证的旧应用和固件。解压后将 OrbitPal.app 放到 `~/Applications/`，以后从这里启动。应用为临时签名，未经 Apple 公证。系统阻止运行时可从可信源码构建，不要关闭系统安全保护。
2. 用 USB 数据线连接一台设备。菜单中选 Codex 或 Qoder Desktop，核对已连接、电量和版本。切换菜单只改变 Mac 端，Qoder 对应 Desktop 客户端。v1.0 默认关闭蓝牙广播。
3. 在对应客户端新建一个任务。主页左滑看任务，再左滑看日历天气。下滑看设置，上滑看消息。设置可在两端同步。共享环境建议先开启匿名任务编号。
4. 按住 BOOT 说话，松开后在 Mac 本地转写。默认不自动发送。录音会替换剪贴板内容，可能经系统同步。需要简体中文语音资源。首次可选「仅复制到剪贴板」。开启自动填入时让光标留在聊天框，先核对是否已有文字，再决定是否手动粘贴。
5. 「设置 → 语音」检查辅助功能。升级后若仍未授权，在系统设置中移除旧副本的辅助功能条目，再添加当前应用，点击重新检测。更新后也请核对登录启动项。
6. 天气默认杭州。选择自选城市时保存城市坐标，搜索非内置城市和获取预报会访问 Open-Meteo。离线仅显示已缓存的有效日期。完全失电后若时钟失效，先连接 Mac 校时。日常操作和排障见 [FIELD.md](FIELD.md)。

## 可选的状态事件

以下命令在源码根目录或 Mac 包的 Tools 目录运行。保留工具的位置，切勿直接转发原始事件。状态事件不会代用户作审批决定。菜单应用运行期间无需再开命令行桥接。

- Qoder Desktop 0.6.12 使用本地数据库和用户级命令 Hook。安装会合并现有常规文件 `~/.qoder/settings.json`，首次备份及适配器存入 `~/Library/Application Support/OrbitPal/Qoder/`。不要分享该目录。下列两条命令按需分别运行。
- Codex 的等待审批需要额外配置。使用第三条命令查看本机片段，按本机支持范围合并，勿覆盖已有配置。保留引用的解释器与脚本路径。参见源码 docs/ENGINEERING.md。

```bash
/usr/bin/python3 bridge/manage_qoder_hooks.py install
# 仅在需要移除 Qoder 事件时运行
# /usr/bin/python3 bridge/manage_qoder_hooks.py remove
python3 bridge/codex_hook.py --config
```

Qoder 使用回环端口 18788，Codex 使用 18789。Qoder 的 AskUserQuestion 等待选择时显示 Needs Review，选择后恢复运行。普通文字提问可能不会触发。QueryEnd 区分完成、停止和错误。单次工具失败允许继续执行。今日完成数按会话去重。客户端版本、权限与事件缺失会影响显示。Hook 只转发精简状态与哈希标识，设备标题来自本地会话数据，打开匿名模式可隐藏标题。

## 升级或换平台

仅限已确认兼容且有备份的设备。应用槽起点 0x10000，容量 4 MiB。资源分区起点 0x410000。先核对版本和备份，退出桥接，只接一台目标板，保持供电。在解压后的固件目录执行下列命令。前三行不写设备。

```bash
python3 -m venv .flash
.flash/bin/python -m pip install esptool==5.7.0
.flash/bin/python flash.py
# 核对本机输出的设备标识后，取消下一行注释并替换 DEVICE_ID
# .flash/bin/python flash.py --write DEVICE_ID
```

工具校验包、芯片、设备标识和分区表，仅更新应用，写后复核。它不检查板上主题资源内容。不得擦除全片。写后等待约 30 秒，若停在 JTAG，请先复位并检查 USB 枚举。重新打开应用，核对设置中的版本、平台、时间和任务。

**回退**　退出应用，用同一板子先前已验证的升级包按上述流程写回，恢复旧 Mac 应用，选择匹配的平台并核对授权。可选 Hook 在替换前用当前安装脚本移除。配置跨版本兼容性需复核，尤其是城市与主题。操作失败时保留错误信息并隐藏设备标识，不要盲目重复写入。

## 从源码构建

在 Apple Silicon Mac 上准备 Swift 工具链、Python 3.12 与 uv。从源码根目录执行。固件和模拟器步骤见 README.md。安装路径可通过 Finder 管理。

```bash
uv venv --python 3.12 .menu
uv pip install --python .menu/bin/python -r mac/requirements.txt
PATH="$PWD/.menu/bin:$PATH" bash mac/build.sh
```

输出为 build/mac/OrbitPal.app。可通过 ORBITPAL_SIGN_IDENTITY 指定本机签名身份，脚本不执行公证。菜单版使用本地语音识别，不含 Whisper。USB 系统麦克风、蓝牙连接与菜单内固件升级不在此版本范围内。
