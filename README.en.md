# Equalizer APO RE

[简体中文](README.md) | English

**Equalizer APO RE** is a modernized **Windows x64** fork of [Equalizer APO 1.4.2](https://sourceforge.net/projects/equalizerapo/). It keeps upstream's low-latency processing and familiar config syntax, while focusing on four practical upgrades: separating speaker/headphone configs from microphone configs, supporting 4-channel True Stereo impulse responses out of the box, bringing over three popular real-time effects from JamesDSP, and making the engine much safer under Windows 11.

<!-- Add a clean Configuration Editor screenshot after installing:
![Equalizer APO RE Configuration Editor](docs/editor.png)
-->

---

## What's Different from Equalizer APO 1.4.2?

| Area | Original Equalizer APO 1.4.2 | Equalizer APO RE (x64) |
| :--- | :--- | :--- |
| **Playback / Capture Split** | Every device shares one `config.txt`; changing anything affects both playback and microphones | Split cleanly into **`playback_config.txt`** (speakers/headphones) and **`capture_config.txt`** (microphones); each side only watches its own files, so tweaking your mic never interrupts playback |
| **Impulse Convolution** | 4-channel IRs only use the first 2 channels on stereo audio; mismatched sample rates fail to load | Native **4-channel True Stereo (2×2 matrix)** support (`LL/LR/RL/RR` and `LL/RL/LR/RR`), plus **high-quality automatic sample-rate conversion** and **IR hot-reload** |
| **Extra DSP Effects** | — | Real-time effects ported from JamesDSP: **Multiband Dynamic Range Compander**, **Live Programmable DSP (EEL2 scripts)**, and **Soundstage Wideness** |
| **Stability & Safety** | Standard processing flow | Built-in protections against Windows 11 audio-service crashes, script freezes, CPU spikes, and loud NaN/Inf blasts (details below) |

### Key Highlights Explained Simply

- **High-quality automatic sample-rate conversion**: In original Equalizer APO, if your impulse response file (say 44.1 kHz) doesn't match your audio device (say 48 kHz or 96 kHz), it refuses to load. Equalizer APO RE includes a high-quality windowed-sinc resampler (using a Blackman-Harris window to keep distortion and noise low) so any IR matches your device automatically without shifting volume.
- **IR hot-reload**: If you overwrite or edit a `.wav` impulse file currently in use on disk, only the pipeline using that file reloads automatically — no restart needed and no interruption to the other pipeline.
- **Windows 11 audio-service friendly EEL2 engine**: Windows 11's audio engine (`audiodg.exe`) enforces strict security rules (ACG/DEP) that block plugins from generating executable machine code (JIT) on the fly, which can cause crashes. We run EEL2 scripts in a safe portable bytecode interpreter instead — no executable memory allocation, rock-solid inside Windows 11 audio.
- **Script limits**. Each loop is capped at 65,536 iterations. All samples, nested loops and channel pairs share one execution budget per audio callback. Exceeding it aborts the script, restores dry audio for the entire block and bypasses the script until reload. Diagnostics are logged asynchronously without blocking audio.
- **Idle CPU-spike protection (FTZ/DAZ)**: During silence or very quiet passages, CPUs can slow down dramatically on tiny near-zero floating-point numbers (denormals). Enabling FTZ/DAZ flushes them to zero to prevent sudden CPU spikes and crackles.
- **Output safety clamp (NaN/Inf guard)**: If a buggy script or filter produces an invalid math result (like divide-by-zero or infinity), it is zeroed out before reaching your speakers or headphones so you never get a painful loud pop.
- **Safe pass-through for unknown endpoints**: If Windows hands over an unusual virtual audio device whose playback/capture role cannot be identified, the engine passes audio through cleanly instead of cutting off sound.

---

## Download & Installation

Each [GitHub Release](../../releases) includes two x64 downloads plus `SHA256SUMS.txt` for verifying file integrity:

1. **Installer: `EqualizerAPO-RE-x64-Setup.exe`**
   - Installs into its own folder (`C:\Program Files\EqualizerAPO RE`), leaving files and old configs inside `C:\Program Files\EqualizerAPO` untouched.
   - **Coexisting with original Equalizer APO**: RE shares the same Windows Audio APO CLSIDs and registry keys as upstream Equalizer APO, so **only one build is active at a time (whichever was installed/registered last takes over system audio)**. Avoid mixing the old Editor with RE; keep the old folder as a backup or uninstall the original version.
   - Installation **requires Administrator privileges**: it registers the 64-bit `EqualizerAPO.dll`, sets up `config\` folder permissions so standard users can save without "Access Denied" errors, and preserves existing configs (copying a legacy `config.txt` to `playback_config.txt` if present in the target `config\` folder).
   - After installing, open **Device Selector as Administrator**, check the playback and/or capture devices you want to process, and reboot (or restart the `Windows Audio` service).
   - Uninstalling from the Start Menu or Windows Installed Apps (requires Administrator privileges) automatically unhooks your devices, briefly restarts the audio service so locked DLLs are cleanly removed, cleans up empty folders, and lets you choose whether to also remove configs and registry backups.

2. **Portable Archive: `EqualizerAPO-RE-x64-Portable.zip`**
   - Extract anywhere to open `Editor.exe` or run `Benchmark.exe` without installing anything (no Administrator privileges needed for offline use).
   - To actually process live Windows system audio from the portable archive, you must run as **Administrator** to register `EqualizerAPO.dll` and attach audio devices in `DeviceSelector.exe`; for most setups, using the installer above is much easier.

> **Windows SmartScreen note**: Because this open-source build is not signed with a paid commercial certificate, Windows SmartScreen may show an "Unknown publisher" prompt. Verify the file against `SHA256SUMS.txt` or build from source if you prefer.

---

## Using Separate Playback & Capture Configs

Your config files live in `<InstallDir>\config\`, and you can switch directly between them from the top toolbar in **Configuration Editor**:

- **`playback_config.txt`**: Used by speakers, headphones, and other playback devices. If missing and a legacy `config.txt` exists in the same folder, playback falls back to `config.txt` automatically.
- **`capture_config.txt`**: Used by microphones and other capture devices. Defaults to pass-through; stereo playback-only effects like `SoundstageWideness` are automatically bypassed on capture devices.
- Power users can override either path via `PlaybackConfigPath` or `CaptureConfigPath` under `HKLM\SOFTWARE\EqualizerAPO`.

### Playback Example (`playback_config.txt`)

```text
# Leave a bit of headroom before stacking effects
Preamp: -6 dB
Filter: ON PK Fc 1000 Hz Gain -2 dB Q 1.0

# 1. 4-Channel True Stereo Convolution
#    Just point to a 4ch WAV; defaults to LL/LR/RL/RR and auto-resamples if needed
Convolution: ir\room_4ch.wav
#    Or pick a specific mode (Auto / TrueStereo / Direct) and channel order (LL_LR_RL_RR / LL_RL_LR_RR):
# Convolution: Mode=TrueStereo Layout=LL_RL_LR_RR File="ir\room_4ch.wav"

# 2. JamesDSP Multiband Dynamic Range Compander (Points ratio range: -1.2..1.2, negative compresses, positive expands)
#    TimeConstant: 0.001–10 s | Granularity: 0–4 | TFResolution: 0=STFT, 1=CWT, 2=CWT-STFT, 3=Gammatone
Compander: TimeConstant=0.22 Granularity=2 TFResolution=0 Points="95:-1; 200:0; 400:1; 800:0; 1600:-1; 3400:0; 7500:1"

# 3. JamesDSP Live Programmable DSP (.eel scripts)
#    Includes 3 starter scripts in config\liveprog\: gain_balance.eel, soft_clipper.eel, mid_side_shaper.eel
Liveprog: File="liveprog\soft_clipper.eel" Params="drive=1.2"

# 4. JamesDSP Soundstage Wideness (30=Narrow, 50=Neutral, 75=Wide)
#    On 5.1/7.1 surround, only stereo pairs are processed; Center (C) and LFE are left untouched.
SoundstageWideness: Level=65
```

### Capture Example (`capture_config.txt`)

```text
Preamp: -3 dB
# Cut low-end rumble and desk thumps below 80 Hz
Filter: ON HP Fc 80 Hz Q 0.707
Compander: TimeConstant=0.22 Granularity=2 TFResolution=0 Points="95:0; 200:0; 400:0; 800:0; 1600:0; 3400:0; 7500:0"
Liveprog: File="liveprog\gain_balance.eel" Params="gain_db=-2;balance=0"
```

> **Tip**: Only load `.eel` scripts you trust. If you store a script outside `config\`, make sure Windows' `LOCAL SERVICE` account has read access (Configuration Editor will warn you if it doesn't).

---

## Rough CPU Usage Reference

Measured offline with `python tests/chains.py` on 10 seconds of 48 kHz stereo audio (results will vary depending on your CPU and IR length):

- **Full Playback Chain** (Preamp + EQ + 4096-tap 4ch True Stereo IR + Compander + EEL2 soft clipper + Soundstage Wideness): **~0.30 s** to process 10 seconds of audio (~**3.0%** of one CPU core in real time, zero clipping).
- **Typical Capture Chain** (Preamp + 80 Hz high-pass + Compander + EEL2 gain script): **~0.11 s** (~**1.1%** of one CPU core in real time).

---

## Building from Source

### What You Need (Windows 10 / 11 x64)
- **Visual Studio 2022 or 2026** with **Desktop development with C++**, **C++ ATL**, and **Windows 10/11 SDK** (CMake, Ninja, and vcpkg come bundled with VS)
- **Qt 6.8+ (MSVC 64-bit)** with Widgets, Svg, Network, and LinguistTools
- **NSIS 3.x** (only needed if you want to build the `.exe` installer)

### Build, Test, and Package in Two Commands

Works in both built-in Windows PowerShell 5.1 and PowerShell 7:

```powershell
# 1. Auto-detect installed tools, build x64 Release, and run all 7 CTest regression suites
.\scripts\build.ps1

# 2. Build the dist/ folder, Setup.exe installer, Portable.zip, and SHA256SUMS.txt
.\scripts\package.ps1
```

If any tool is installed in a custom path, point to it with environment variables:

```powershell
$env:EAPO_VS     = 'D:\Visual Studio'
$env:EAPO_QT     = 'C:\Qt\6.8.3\msvc2022_64'
$env:EAPO_WINSDK = '10.0.26100.0'   # Optional; defaults to the latest installed SDK
$env:VCPKG_ROOT  = 'C:\vcpkg'       # Optional; prefers VS bundled vcpkg
$env:EAPO_NSIS   = 'C:\Program Files (x86)\NSIS\makensis.exe'
```

### Quick Local Deploy & Rollback for Developers (Optional)

If you already have `EqualizerAPO RE` installed and want to test local changes with automatic backups (run as Administrator to apply):

```powershell
.\scripts\deploy-local.ps1 -WhatIf   # Dry-run preview
.\scripts\deploy-local.ps1           # Back up existing install, deploy, and restart Windows Audio
.\scripts\rollback-local.ps1         # Restore the latest backup
```

---

## License & Credits

- Equalizer APO RE additions and changes are licensed under **[GNU GPLv3](LICENSE)**.
- Complete credits, upstream commit references, and third-party dependency licenses (Equalizer APO 1.4.2, JamesDSP / JDSP4Linux, muparserx, libHybridConv, FFTW3, libsndfile, Qt 6, TCLAP) are listed in **[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)** and [License.txt](License.txt).
- Many thanks to **Jonas Thedering** (Equalizer APO) and **James Fung / Audio4Linux** (JamesDSP) for their open-source work.
- Developed with AI coding assistance under human direction, multiple rounds of line-by-line code review, and automated testing.
