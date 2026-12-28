# Equalizer APO RE

简体中文 | [English](README.en.md)

**Equalizer APO RE** 是基于开源软件 [Equalizer APO 1.4.2](https://sourceforge.net/projects/equalizerapo/) 重置和优化的 **Windows x64** 系统级音效工具。它保留了原版低延迟和原有配置语法的兼容性，重点补上了 4 件事：把播放设备和麦克风的配置彻底拆开、直接支持四通道真立体声脉冲、把 JamesDSP 上好用的三个实时音效搬了过来，并把 Windows 11 下的稳定性和防爆音保护做扎实了。

<!-- 实机安装后可放入干净的配置编辑器截图：
![Equalizer APO RE 配置编辑器](docs/editor.png)
-->

---

## 核心特性（相对原版 Equalizer APO 1.4.2）

| 模块 | 原版 Equalizer APO 1.4.2 | Equalizer APO RE (x64) |
| :--- | :--- | :--- |
| **播放 / 捕获配置** | 所有设备共用单一 `config.txt`，改任一配置会同时影响播放和麦克风设备 | 彻底拆分为 **`playback_config.txt`**（播放）与 **`capture_config.txt`**（麦克风），各自只监听自己用到的文件，改麦克风配置完全不影响正在播放的声音 |
| **脉冲响应卷积** | 4 通道脉冲在立体声下只用前 2 通道；脉冲和声卡采样率不一致直接报错不工作 | 原生支持 **4 通道真立体声（True Stereo 2×2 矩阵）**（支持 `LL/LR/RL/RR` 和 `LL/RL/LR/RR`），支持 **高质量自动采样率转换** 与 **IR 热更新** |
| **高级 DSP 效果** | — | 移植 JamesDSP 核心算法：**多频段动态范围压扩器（Compander）**、**实时可编程 DSP（Liveprog / EEL2 脚本）**、**声场宽度（Soundstage Wideness）** |
| **实时与系统安全** | 原生处理流程 | 针对 Windows 11 音频服务做了多项防崩溃、防假死和防炸耳保护（见下方详细说明） |

### 关键特性说明

- **高质量自动采样率转换**：原版 Equalizer APO 遇到脉冲文件（比如 44.1 kHz）和声卡（比如 48 kHz / 96 kHz）采样率不一致时会直接报错不工作；我们内置了高质量重采样算法（用 Blackman-Harris 窗压低失真和杂音），无论采样率一不一致都能自动匹配直接播，且音量不会跑偏。
- **IR 热更新**：直接替换或修改硬盘上正在使用的 `.wav` 脉冲文件时，只有用到这个文件的那一侧（比如播放设备）会自动重新加载，不用重启软件也不会打断麦克风。
- **Windows 11 音频服务兼容（安全 EEL2 引擎）**：Windows 11 的音频核心进程 `audiodg.exe` 有严格的安全防护（ACG/DEP），不允许插件在内存里现场生成可执行机器码（JIT），强行用会被拦掉甚至导致音频服务闪退。我们把 EEL2 脚本改成安全的字节码解释执行，不申请危险内存，在 Windows 11 音频服务里稳稳运行。
- **脚本执行保护**：每个循环最多运行 65,536 次。每次音频回调中的所有采样、嵌套循环和声道对共享执行预算。超限时立即终止脚本，整块输出原始音频，并旁路该脚本直到更新并重新加载。诊断信息异步记录，不阻塞音频处理。
- **静音低占用保护（FTZ/DAZ）**：静音或极微弱声音时，CPU 计算接近 0 的极小尾数（次正规数）会突然飙高占用；打开 FTZ/DAZ 后直接归零，避免无故爆音卡顿。
- **异常数值防炸耳（NaN/Inf 熔断）**：万一某个脚本或滤波器算出“除以零 / 无穷大”这类异常数字，输出前直接归零截断，防止刺耳爆音伤耳朵和耳机。
- **未知设备安全直通**：如果碰到识别不出是播放还是麦克风的特殊虚拟声卡，不会报错断音，而是直接原样放行声音。

---

## 下载与安装

在 [Releases](../../releases) 页面提供两种包（附带 `SHA256SUMS.txt` 用来核对文件完整性）：

1. **安装版：`EqualizerAPO-RE-x64-Setup.exe`**
   - 默认装到独立文件夹 `C:\Program Files\EqualizerAPO RE`，不会覆盖原版 `C:\Program Files\EqualizerAPO` 里的文件和旧配置。
   - **关于与原版共存**：RE 与原版共用同一组 Windows 音频组件 ID 和注册表键，因此**同一时间只会有一套生效（后安装的那套会接管系统音效）**；建议不要混用原版的旧编辑器，装好后直接用 RE 自带的配置编辑器和设备选择器即可（原版目录可留作备份，也可直接卸载）。
   - 安装过程**需要管理员权限**：会自动完成 64 位音效组件注册、设置好 `config\` 文件夹的读写权限（普通用户打开编辑器就能直接保存，不会报“拒绝访问”），并保留你原来的配置文件；如果目录里有旧版 `config.txt`，会自动复制一份变成 `playback_config.txt`。
   - 装完后以**管理员身份**打开 **设备选择器（Device Selector）**，勾选你想开启音效的耳机/音箱或麦克风，按提示重启电脑（或重启一次 Windows 音频服务）就能听到效果。
   - 卸载时从开始菜单或 Windows“已安装的应用”里卸载（需要管理员权限），会自动解除声卡挂载、短暂重启音频服务把占用的文件清干净，卸载界面还可以自由选择要不要一并删掉配置文件和注册表备份。

2. **便携版：`EqualizerAPO-RE-x64-Portable.zip`**
   - 免安装压缩包，解压就能直接双击 `Editor.exe` 体验配置界面，或者用 `Benchmark.exe` 做离线音效测试（离线使用不需要管理员权限）。
   - 如果想用它真正接管电脑系统声音，**需要以管理员身份**手动注册 `EqualizerAPO.dll` 并运行 `DeviceSelector.exe` 挂载声卡驱动；嫌麻烦的话还是直接用上面的安装版最省心。

> **关于 Windows 安全警告**：个人开源软件没买付费代码签名证书，下载运行 `.exe` 时 Windows SmartScreen 可能会弹窗提醒“未知发布者”。核对完 `SHA256SUMS.txt` 确认无误后点“仍要运行”即可，不放心也可以直接拉源码自己编。

---

## 播放与麦克风分开配置怎么用？

所有配置文件都在安装目录下的 `config\` 文件夹里，打开 **配置编辑器** 顶部可以直接切换：

- **`playback_config.txt`（播放配置）**：专门管耳机、音箱等输出设备。如果这个文件不存在、但同目录有老的 `config.txt`，会自动兼容读取老文件。
- **`capture_config.txt`（捕获配置）**：专门管麦克风等输入设备。默认原声直通；只适合立体声播放的“声场宽度”放到麦克风配置里也会自动跳过。
- 想自定义配置路径的话，可以在注册表 `HKLM\SOFTWARE\EqualizerAPO` 里添加 `PlaybackConfigPath` 或 `CaptureConfigPath`。

### 播放配置示例（`playback_config.txt`）

```text
# 建议先留一点音量余量，防止叠加音效后破音
Preamp: -6 dB
Filter: ON PK Fc 1000 Hz Gain -2 dB Q 1.0

# 1. 四通道真立体声脉冲卷积
#    直接填 4 通道 WAV 路径就行，默认按 LL/LR/RL/RR 处理，采样率不同会自动转换
Convolution: ir\room_4ch.wav
#    如果手头的脉冲声道顺序不同，或者想强制指定模式，可以写成下面这样：
# Convolution: Mode=TrueStereo Layout=LL_RL_LR_RR File="ir\room_4ch.wav"

# 2. JamesDSP 多频段动态范围压扩器（把不同频段的响度动态调得更均衡或更有层次；Points 系数范围 -1.2~1.2，负数压缩、正数扩展）
#    TimeConstant: 反应速度(0.001–10秒) | Granularity: 细腻度(0–4) | TFResolution: 算法(0=STFT 1=CWT 2=CWT-STFT 3=时域Gammatone)
Compander: TimeConstant=0.22 Granularity=2 TFResolution=0 Points="95:-1; 200:0; 400:1; 800:0; 1600:-1; 3400:0; 7500:1"

# 3. JamesDSP 实时可编程 DSP（运行 .eel 音效脚本）
#    安装包自带了 3 个现成脚本放在 config\liveprog\：gain_balance.eel、soft_clipper.eel、mid_side_shaper.eel
Liveprog: File="liveprog\soft_clipper.eel" Params="drive=1.2"

# 4. JamesDSP 声场宽度（30=较窄，50=原声不变，75=最宽；5.1/7.1 音箱下不会碰中置人声和低音炮）
SoundstageWideness: Level=65
```

### 麦克风配置示例（`capture_config.txt`）

```text
Preamp: -3 dB
# 切掉 80 Hz 以下的喷麦、空调和桌子震动低频噪音
Filter: ON HP Fc 80 Hz Q 0.707
Compander: TimeConstant=0.22 Granularity=2 TFResolution=0 Points="95:0; 200:0; 400:0; 800:0; 1600:0; 3400:0; 7500:0"
Liveprog: File="liveprog\gain_balance.eel" Params="gain_db=-2;balance=0"
```

> **小提醒**：使用 `Liveprog` 时只加载来源靠谱的 `.eel` 脚本；如果脚本没放在 `config\` 文件夹里，要保证系统音频服务（`LOCAL SERVICE`）有权限读到它，否则编辑器会红字提醒你把它拷进 `config\`。

---

## 性能大概占多少 CPU？

用自带脚本 `python tests/chains.py` 离线跑了一段 10 秒 48 kHz 立体声音频，实测大概参考如下（不同 CPU 和脉冲长度会有差异）：

- **播放全开**（前级增益 + 均衡器 + 4096 采样四通道脉冲 + 动态压扩 + EEL2 软削波脚本 + 声场宽度）：跑完 10 秒音频只用了约 **0.30 秒**，折合实时播放大概只占单核 CPU **3%** 左右，没有削波破音。
- **麦克风常用链**（前级增益 + 80 Hz 低切 + 动态压扩 + EEL2 增益脚本）：跑完 10 秒音频约 **0.11 秒**，折合实时只占单核 CPU **1.1%** 左右。

---

## 自己动手从源码编译

### 需要提前装好的工具（Windows 10 / 11 64 位）
- **Visual Studio 2022 或 2026**：勾选“使用 C++ 的桌面开发”、**C++ ATL** 和 **Windows 10/11 SDK**（CMake、Ninja、vcpkg 都在 VS 里自带了）
- **Qt 6.8 或更新版本（MSVC 64 位）**：包含 Widgets、Svg、Network、LinguistTools
- **NSIS 3.x**：只有你想自己打 `.exe` 安装包时才需要装

### 两条命令完成编译、测试和打包

打开 Windows 自带 PowerShell（5.1 或 7 都行），在仓库根目录直接跑：

```powershell
# 1. 自动找齐本地工具，编译 64 位 Release 版并跑完 7 项自动测试
.\scripts\build.ps1

# 2. 自动打包出 dist 便携目录、Setup.exe 安装包、Portable.zip 便携包和 SHA256 校验文件
.\scripts\package.ps1
```

如果脚本没在常见路径找到你的工具，直接设一下环境变量告诉它路径就行：

```powershell
$env:EAPO_VS     = 'D:\Visual Studio'
$env:EAPO_QT     = 'C:\Qt\6.8.3\msvc2022_64'
$env:EAPO_WINSDK = '10.0.26100.0'   # 可选，不填默认用系统最新的 SDK
$env:VCPKG_ROOT  = 'C:\vcpkg'       # 可选，不填优先用 VS 自带的 vcpkg
$env:EAPO_NSIS   = 'C:\Program Files (x86)\NSIS\makensis.exe'
```

### 开发者本地快捷覆盖和一键还原（可选）

如果本机已经装好了 `EqualizerAPO RE`，改完代码想快速覆盖上去实听、出了问题还能一键恢复原样，可以以管理员身份跑：

```powershell
.\scripts\deploy-local.ps1 -WhatIf   # 先预览会动哪些文件，不真的改动
.\scripts\deploy-local.ps1           # 自动先备份一份，再覆盖并重启音频服务
.\scripts\rollback-local.ps1         # 一键还原到最新备份
```

---

## 开源许可与致谢

- 本项目的修改和新增代码采用 **[GNU GPLv3](LICENSE)** 开源协议。
- 所有引用的上游开源项目和第三方库（Equalizer APO 1.4.2、JamesDSP / JDSP4Linux、muparserx、libHybridConv、FFTW3、libsndfile、Qt 6、TCLAP）的原作者、版本和许可证都完整记录在 **[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)**，原版许可文件保留在 [License.txt](License.txt)。
- 感谢 **Jonas Thedering**（Equalizer APO）和 **James Fung / Audio4Linux**（JamesDSP）做出的优秀开源工作。
- 本项目在架构重构、功能移植和测试编写过程中结合了 AI 编程工具辅助完成，并经过人工需求规划、多轮逐行审查与自动化测试验证。
