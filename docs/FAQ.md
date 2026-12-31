# OrbitPal 常见问题

适用于 v1.1.0 Mac 应用。[安装与回退](INSTALL.md) · [操作指南](FIELD.md) · [改进计划](../TODO.md)

<a id="speech"></a>

## 备忘录能听写，为什么设备仍显示「转写错误」？

先检查 OrbitPal 能否识别普通话模型。备忘录能听写，说明系统听写可用。OrbitPal v1.1.0 会在读取音频前检查 Apple 的 [SpeechTranscriber 已安装语言列表](https://developer.apple.com/documentation/speech/speechtranscriber/installedlocales)，只有精确找到 `zh_CN` 才会继续。[查看版本代码](https://github.com/BORGOD-CL/OrbitPal/blob/v1.1.0/bridge/LocalSpeech.swift#L7)

### 怎样检查当前安装的应用？

在 Mac 终端运行以下命令。它只向应用内的转写程序提供一秒静音，不录音、不接触剪贴板，也不需要连接设备。若有多份应用，请先在 Finder 确认正在使用的版本。默认检查个人应用程序目录，若安装在系统应用程序目录，把第一行改成 `app="/Applications/OrbitPal.app"`。

```sh
app="$HOME/Applications/OrbitPal.app"
head -c 32000 /dev/zero | "$app/Contents/Resources/Engine/LocalSpeech"
echo "Exit code: $?"
```

| 结果 | 含义与下一步 |
| --- | --- |
| `127` 或找不到文件 | 转写程序没有启动。核对应用目录及解压是否完整，先别重装模型。 |
| `2` | 程序没有匹配到 `zh_CN`。可能缺少模型，也可能是语言标识不同。此时录音音量和辅助功能权限均不影响这个检查。 |
| `0` | 静音自检通过。继续用设备试录，实际识别效果仍需验证。 |
| 其他结果或长时间无响应 | 记下退出码、系统版本和应用版本。设备上的「转写错误」也可能由引擎异常或超时触发。 |

### 返回 2，或普通话模型下载不成功怎么办？

1. 联网，检查「系统设置 → 键盘 → 听写」中是否已启用中国大陆普通话。即使能在备忘录听写，也请用上面的命令复查。
2. 如果模型仍无法下载，尤其是刚升级过 macOS，可用下面的命令查看已安装的 Command Line Tools for Xcode（CLT）软件包版本。若没有安装记录，无需仅凭这一点安装整套 Xcode。
3. 如果「系统设置 → 通用 → 软件更新」提供适配当前系统的 CLT 更新，可更新后重试普通话模型下载，再运行静音自检。[Apple 的 CLT 版本检查与更新说明](https://developer.apple.com/documentation/xcode/installing-the-command-line-tools/)
4. 如果仍返回 2，请反馈 macOS、OrbitPal、CLT 版本及退出码。若有检测工具的输出，附上系统匹配的语言标识即可。无需提交语音、用户名、会话或设备编号。

```sh
pkgutil --pkg-info=com.apple.pkg.CLTools_Executables
```

**实测案例**　M2 Pro 升级到 macOS 27.3 后，备忘录的中英文听写可用，OrbitPal 仍返回 2。使用者反馈，更新 CLT 至 27.0 后成功下载语言包。该案例没有证明 CLT 是唯一原因，也没有把 27.0 设为通用依赖。下载后的静音退出码和设备端完整流程尚待确认。

## 自检通过，为什么没有自动填入？

把光标放进空白聊天框，按住 BOOT 到出现计时，说一句话后松开，保持焦点。先看草稿，再检查剪贴板。确认只填入一次、没有自动发送。若显示 Copied 且输入框为空，按 ⌘V 粘贴。已有文字时先别重复粘贴。检查「仅复制」和当前应用的辅助功能授权。[详细步骤](FIELD.md)

<a id="ble-after-idle"></a>

## 长时间闲置后设备自动关机，开机后蓝牙不再回连怎么办？

**已收到实机反馈，待复现。** 设备此前已配对。长时间闲置后观察到关机，重新开机未自动连接，尝试从设置恢复也没有成功。此次通过在 Mac 上忽略设备、重新配对恢复。关机触发条件和回连失败原因仍待确认。

1. 先确认使用原来配对的 Mac 和同一个平台，蓝牙已开启，OrbitPal 正在运行。拔掉 USB 观察设备和菜单状态。需要尽快继续工作时，可先用 USB 连接。
2. 若方便排查，在清除配对前记下闲置时长、电量、是否出现开机动画、Mac 是否也休眠，以及设置里操作的位置与提示。请别公开配对码和设备标识。
3. 若仍无法连接，可在 macOS「系统设置 → 蓝牙」中只忽略对应设备，再按[通过 USB 重新配对](INSTALL.md#ble-pairing)操作。此步骤会移除原配对关系，仅作为临时恢复办法。多人使用时先确认设备归属。

## USB 和 Offline 反复切换，或菜单显示 Check bridge or settings？

先区分供电与数据连接，确认有没有旧桥接占用串口和事件端口。[查看连接排查步骤](INSTALL.md#mac-compat)
