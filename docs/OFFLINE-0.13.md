# BSI Watch 0.13 · 电池模式、独立计时和后续工作

## 为什么 1.75C 不采用 PCF85063 驱动

本次核对的是 [1.75C 原理图和 PCB 贴片图](https://github.com/waveshareteam/ESP32-S3-Touch-AMOLED-1.75C/blob/82f19733b9480e1c5f4fd843e996497605f286be/hardware/schematic/ESP32-S3-Touch-AMOLED-1.75C-schematic.pdf)，参考代码为 [官方电源示例](https://github.com/waveshareteam/ESP32-S3-Touch-AMOLED-1.75C/blob/82f19733b9480e1c5f4fd843e996497605f286be/examples/arduino/examples/03_LVGL_AXP2101_ADC_Data/05_LVGL_AXP2101_ADC_Data.ino)。

- [产品页](https://docs.waveshare.com/ESP32-S3-Touch-AMOLED-1.75C)概述提到 RTC，但没有给出独立日历芯片型号。U1 是 ESP32-S3，X1 为 40 MHz。U1 的 XTAL_32K_P/N 接 GPIO15、16，板上分别用于 I²C SDA 和音频 MCLK。不要把这两个引脚改为外接低速晶振。
- U7 AXP2101 的 RTCLDO、VCC-RTC 和 VBACKUP 是供电网络。原理图和贴片图中未发现独立 RTC、专用 32.768 kHz 晶振。实机 0x51、0x68、0x32、0x52 未应答。这只说明当前板和已查资料不支持直接假定外部 RTC。官方依赖库包含 PCF 头文件，1.75C 的七个 Arduino 示例没有专用 RTC 初始化示例。明确列出 PCF85063 的是[非 C 版](https://github.com/waveshareteam/ESP32-S3-Touch-AMOLED-1.75)。
- 固件实际 SDK 配置为 CONFIG_RTC_CLK_SRC_INT_RC、CONFIG_ESP_TIME_FUNCS_USE_RTC_TIMER、CONFIG_ESP_TIME_FUNCS_USE_ESP_TIMER，未开启 CONFIG_PM_ENABLE。依据[乐鑫系统时间](https://docs.espressif.com/projects/esp-idf/en/v5.4/esp32s3/api-reference/system/system_time.html)及[浅睡与唤醒](https://docs.espressif.com/projects/esp-idf/en/v5.4/esp32s3/api-reference/system/sleep_modes.html)实现手动浅睡。片内 RC 存在温漂，不能承诺石英表精度。

## 操作与边界

- 默认 60 秒待机，再过 300 秒息屏。关闭待机动画则等第一段时间后直接息屏。短按 PWR 可直接息屏，长按约 4 秒是硬件关机，会失去连续供电。
- 开启「电池省电」，电池有效、无外电、无 USB 会话、没有录音和配网、没有 Wi-Fi 或 BLE 活动连接时，息屏约 3 秒后暂停广播、关闭未连接的 Wi-Fi、让 CO5300 进入休眠、尝试浅睡。GPIO0、触摸中断可唤醒。定时检查 PWR 短按和 USB 接入，常规周期 800 ms，触摸中断不可用时 120 ms。已连接 Wi-Fi 或 BLE 时保留连接，只停屏幕刷新。浅睡期间不会主动发现新的无线主机，先唤醒再连接。
- 下滑进设置，向上滚动列表可见电池百分比、电压、时钟来源、离线校时和累计浅睡。Mac 表示近期桥接校时，NTP 表示近期网络校时，RTC 表示设备自行走时，-- 表示尚无可信时间。软复位后仅在保留内存校验、时间范围、复位类型和片内计数连续性均符合要求时尝试恢复。冷启动不把上次写入的时刻冒充当前时间。
- 首次校时可用 Mac，或连接已配置且可联网的 Wi-Fi 通过 NTP 校时。完全断电且无网络时进入「离线校时」，点按或按住年月日时分的加减键，按北京时间保存，秒归零。桥接持续校时时禁止手工覆盖，后续有效校时以主机或网络为准。
- 主机重连日志 On reconnect 记录校时前整秒差值、启动时间、复位原因、电量、电压、浅睡次数及秒数。只用于排障，不是功耗计。时间连续性判定结合 up、secs、before 与 reset，不能只看重连后的表盘。

## 验收顺序

1. 接电校时，先确认电量有余量。拍下时间、日期和累计浅睡。断开 USB，确保无已连接的 Wi-Fi 或 BLE，短按 PWR 后放置至少 60 秒。
2. 在插回 USB 之前短按 PWR 或触屏。确认时间前进、日历正确、累计浅睡增加，再接线读取日志。重复触摸、BOOT、PWR 和 USB 唤醒，关注是否重启或不能重新枚举。随后做 1 小时、8 小时和跨日测试，记录开始/结束电量、时间偏差和环境温度。续航数字要用实测支撑。
3. 比较开关省电模式的电流。若关屏后无法稳定恢复，先关闭「电池省电」并使用 0.12 备份。未更改充电电流、截止电压、AXP 供电轨或 BLE 配对资料。

## 其余开发排期

| 优先级 | 当前进展 | 验收条件 |
|---|---|---|
| P0 续航与计时 | 软件门控、离线校时、时钟保护、板端统计 | 完成上面的电池实测，排除触摸误唤醒、反复重连和时钟跳变 |
| P1 Qoder 接入 | 新增只向本机传状态与匿名会话标识的命令 Hook，多会话和过期测试 | 在目标机确认 Qoder 版本、配置来源及权限，真实并发任务和失败恢复 |
| P1 语音 | 区分 USB 实时和本地录音边框，最后 3 秒变色 | 在目标应用核实开始、结束、取消快捷键，再实现可关闭且只在聊天框生效的 BOOT 联动，严禁自动回车 |
| P2 扬声器 | 保留现有 UAC 输入与 CDC | 独立分支接 ES8311，先限音量、按键静音、回声和 USB 并发测试，再试双向语音 |
| P2 礼物交付 | 双固件、角色、节日与回退机制 | 多台硬件验证电池、主题授权和成员配置，清除测试数据后再批量交付 |

## Qoder Hooks 适配

参考 [Qoder 官方 Hooks](https://docs.qoder.com/qoder/hooks) 和[事件载荷](https://docs.qoder.com/extensions/hooks)。在将长期使用的工程路径执行 `python3 bridge/qoder_hook.py --config` 查看配置片段。核对本机版本支持的事件后，只合并所需项目到目标工程的 .qoder/settings.local.json 中，保留其他 hooks，不要覆盖原文件。未自动安装。

桥接启动后监听 127.0.0.1:18788/event。新命令只读 stdin，发状态与 session_id 的散列前缀，不转发正文和文件路径，无权限决定、无标准输出，服务不可达时静默退出。UserPromptSubmit、PreToolUse、PostToolUse 表示运行，PermissionRequest 表示等待，StopFailure 表示错误，Stop、SessionEnd 移除会话。等待优先于错误和运行，最多向设备报告 8 个运行会话。带 slot 的状态最长保留 15 分钟，错误 30 秒，旧无 slot 事件仍为 30 秒。完成计数仍依赖目标环境的数据源。

## 0.13 出包验证记录

- 两版构建成功，Codex 已写入实机并校验。Qoder 只验证构建、协议和模拟。46 项桥接测试通过，包括多会话、匿名字段和故障降级。256 种省电开关组合、RTC 计数倒退与坏数据拦截、旧设置迁移、2027 全年测试均通过。
- Codex 实板在 USB 供电下暂停校时，息屏 20 秒。帧数不增加，时钟前进 20 秒，来源切换为 RTC，未触发电池浅睡。离线编辑页打开和返回、日历天气、烟花、设置、待机回归通过，Mac 仍识别 BSI Watch Mic。未实际改动当前日期。此验证不能替代电池供电测试。
- 本轮没有关闭 PMU、没有整片擦除、没有改动电脑的系统麦克风选择和 Qoder 用户设置。0.13 的发布记录只包含项目内容和测试指标。
