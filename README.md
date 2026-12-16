# Orbitalis · VST3 1.0.0 / UI 1.1

**内部测试版 · Internal test build**  
Apple Silicon (arm64) · macOS 14.4+ · VST3

## 中文安装指南

Orbitalis 是空间运动音频效果器。请使用原生 Apple Silicon 模式的 VST3 宿主，例如 Ableton Live 或 REAPER。本包不支持 Intel Mac、仅以 Rosetta 运行的宿主、Windows、AU 或 AAX。插件管理器中显示 1.0.0 属正常现象，1.1 指界面版本。

### 安装前检查

安装包未签名，插件只有本地临时签名，均未获 Apple 公证。macOS 可能提示无法验证开发者或无法确认文件不含恶意软件。这条提示本身不能判断文件是否安全。仅在信任发送者且独立核对下方 SHA-256 后继续。若校验不符、提示文件损坏或检测到恶意软件，请停止安装并联系发送者。

1. 解压 ZIP。保存工程并完全退出所有音频宿主。安装会替换系统目录中的同名插件，先把旧版备份到插件扫描目录以外。
2. 双击 `Orbitalis-1.0.0-UI1.1-arm64.pkg`，按提示安装，可能需要管理员授权。安装器仅部署插件到下方系统路径，不需要手动拖入文件或双击 VST3。
3. 若仅出现“Apple 无法验证”提示，点“完成”。确认来源及校验值后，前往“系统设置 → 隐私与安全性”，若出现与刚才被拦截文件同名的“仍要打开”选项，可单独确认。若没有该选项或设备受管理，请联系管理员或索取已公证版本。不要关闭系统安全保护。
4. 重启宿主。Live 中进入设置 → 插件，启用 VST3 系统文件夹并重新扫描。REAPER 中进入偏好设置 → 插件 → VST，重新扫描。搜索 Orbitalis 并插入音频轨。默认 CH1 只读取左声道，测试双声道素材可选 SUM。
5. 若插件未出现，检查系统版本、宿主架构和下方路径，并检查用户目录中是否有旧副本。若扫描时再次提示无法验证插件，按第 3 步核对提示中的文件名，随后重新扫描。

**卸载或回退**　退出宿主，仅将下方系统路径中的 Orbitalis.vst3 移到废纸篓。如需回退，将备份放回原位，重启宿主并重新扫描。不要删除整个 VST3 文件夹。

## English installation guide

Orbitalis is a spatial motion audio effect. Use a native Apple Silicon VST3 host such as Ableton Live or REAPER. This package does not support Intel Macs, Rosetta-only hosts, Windows, AU or AAX. The plug-in manager displays 1.0.0. The UI revision is 1.1.

### Before installation

The installer is unsigned. The plug-in has an ad hoc signature only. Neither is Apple-notarized. A macOS verification warning alone cannot establish whether the file is safe. Proceed only if you trust the sender and independently verify the SHA-256 below. Stop and contact the sender if the checksum differs, macOS reports damage or malware is detected.

1. Extract the ZIP. Save your sessions and quit all audio hosts. Back up any existing copy outside all plug-in scan folders. Installation replaces the system copy.
2. Double-click `Orbitalis-1.0.0-UI1.1-arm64.pkg` and follow Installer. Administrator approval may be required. The installer places only the plug-in at the system path below. Do not launch the VST3 directly.
3. If macOS only reports that Apple could not verify the file, click Done. After verifying its origin and checksum, go to System Settings → Privacy & Security. If Open Anyway appears for that specific file, you may confirm it individually. If unavailable or managed, contact your administrator or request a notarized build. Keep system protections enabled.
4. Restart your host. In Live, open Settings → Plug-Ins, enable the VST3 system folder and rescan. In REAPER, use Preferences → Plug-ins → VST and rescan. Insert Orbitalis on an audio track. CH1 reads the left channel only. Try SUM for both channels.
5. If missing, check macOS, host architecture, the installation path and older user copies. If scanning triggers a verification warning for the plug-in, check the exact filename as in step 3 and rescan.

**Uninstall or roll back** — Quit your DAW. Move only Orbitalis.vst3 at the system path to the Trash. Restore your backup there if needed, restart and rescan. Keep the VST3 folder intact.

## 路径与校验 / Paths and verification

- 系统安装位置 / System installation — `/Library/Audio/Plug-Ins/VST3/Orbitalis.vst3`
- 检查重复副本 / Check for duplicates — `~/Library/Audio/Plug-Ins/VST3/Orbitalis.vst3`
- [Apple 安全说明 / Apple guidance](https://support.apple.com/102445)

在解压目录中运行以下命令。请通过可信渠道另行核对散列值，随包校验文件只能检查传输完整性。  
Run in the extracted folder. Confirm the digest through a trusted separate channel. The included checksum file only checks transfer integrity.

```sh
shasum -a 256 Orbitalis-1.0.0-UI1.1-arm64.pkg
```

SHA-256 · `88488743ce6016ac74b78475e51a418e0fe6f2f3d8da86dfc333646678c3b38d`

## 开发者说明 / Developer notes

核心测试需要 CMake 3.22 及 C++17。完整构建另需本地 JUCE 源码，以下命令关闭自动系统安装。请从 main 创建分支，提交前运行测试，保留参数 ID 和状态兼容性。单粒子耳机监听在 350° 附近的主观音量变化仍待复核。

JUCE / C++17 spatial motion VST3 for stereo and surround layouts through 9.1.6.
The hardware UI revision is 1.1. The plug-in identity remains ORBL/ORB1, version 1.0.0.

## Core tests

Use CMake 3.22 or newer and a C++17 compiler.

```sh
cmake -S . -B build/core -DORBITALIS_CORE_ONLY=ON
cmake --build build/core --parallel
ctest --test-dir build/core --output-on-failure
```

## macOS ARM64 integration

Supply a local JUCE checkout. Disable system installation for development builds.

```sh
cmake -S . -B build/dev -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES=arm64 -DJUCE_PATH=/path/to/JUCE -DORBITALIS_HOST_TEST=ON -DORBITALIS_INSTALL_RELEASE=OFF
cmake --build build/dev --config Release --parallel
ctest --test-dir build/dev -C Release --output-on-failure
```

## Collaboration

Branch from main and open a pull request. Include a reproduction, host, sample rate, layout, and test results for audio changes. Preserve parameter IDs and state compatibility. Keep build artifacts and local SDKs out of Git.

## Open listening issue

Stereo headphones, Init Orbit, one voice, no modifiers. Listen near 350 degrees. At 48 kHz, 240 frames per block and 1 kHz input the offline summed channel power stayed within 0.000005 dB. Compare perceived loudness with the recorded stereo output in Live before changing the panning law. The current stereo speaker anchors are at ±30 degrees.
