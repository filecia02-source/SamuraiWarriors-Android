<p align="center">
  <img src="docs/banner.jpg" alt="Samurai Warriors Android Native Port Banner" width="100%" />
</p>

<h1 align="center">Samurai Warriors — Android Native Port</h1>

<p align="center">
  <img src="https://img.shields.io/badge/Platform-Android%20ARM64--v8a-3DDC84?style=for-the-badge&logo=android&logoColor=white" alt="Android ARM64" />
  <img src="https://img.shields.io/badge/Renderer-Vulkan%201.1-AC162C?style=for-the-badge&logo=vulkan&logoColor=white" alt="Vulkan 1.1" />
  <img src="https://img.shields.io/badge/Target-60%20FPS-F5A623?style=for-the-badge" alt="60 FPS" />
  <img src="https://img.shields.io/badge/Engine-Static%20Recompilation-1E293B?style=for-the-badge" alt="Static Recompilation" />
</p>

<p align="center">
  A native <strong>ARM64 Android</strong> port of <strong>Samurai Warriors (Original Xbox, 2004)</strong> powered by static x86-to-C++ recompilation, a custom Vulkan 1.1 mobile renderer, ultrawide aspect scaling, and native 360° touch-gesture battle camera controls.
</p>

---

## Key Features

- **Native ARM64 Execution (Not an Emulator):** The original Xbox executable (`default.xbe`, XDK 5849, Title ID `0x4B4F0006`) is statically recompiled into native C++ and compiled directly to `arm64-v8a` machine code.
- **Mobile-Optimized Vulkan 1.1 Renderer:**
  - Unified TBDR color + depth clear render pass (`LOAD_OP_DONT_CARE`) to minimize external DRAM bandwidth on **Mali** and **Adreno** mobile GPUs.
  - **Fast Effects (1× Blur)** option keeps off-screen post-processing/blur targets at native 1× Xbox resolution while rendering the main 3D scene at up to 200% resolution.
  - Configurable **Render Resolution (20%–200%)**, **Anti-Aliasing** (`OFF`, `SMAA`, `MSAA 2X`, `MSAA 4X`), **Anisotropic Filtering** (`OFF`–`16X`), **Fog**, **V-Sync**, **Frame Skip**, and **HDR10** output.
- **True Widescreen & Ultrawide (16:9 / 20:9):** Automatically crops the original Xbox 4:3 overscan borders (`640×448`) and scales the 3D perspective projection (`D3DXMatrixPerspectiveFovRH`) to fill modern Android screens with zero black bars and zero horizontal stretching.
- **Native 360° Touch-Gesture Battle Camera:** The original Xbox release had no right-stick battle camera rotation; this port hooks the battle camera controller to provide smooth 360° horizontal orbit and vertical pitch tilt via screen swipe (or right stick on physical controllers), with automatic camera-relative movement and `LT` snap-to-back recentering.
- **Customizable Controls & Gamepad Support:** Full touch overlay with layout & opacity editor, gesture/floating/fixed camera modes, plus plug-and-play Bluetooth/USB controller support via SDL3.

---

## Performance & Device Tier Guide

Because static recompilation eliminates CPU emulation overhead, performance on Android is primarily **GPU fill-rate and memory-bandwidth bound**. Below are estimated performance targets across Android hardware tiers (benchmarked against real-device testing on **Infinix Smart 10 / Mali-G57**):

| Device Tier | Example SoC / GPU | Lowest Playable Settings | Est. FPS (Lowest) | Highest Recommended Settings | Est. FPS (Highest) |
| :--- | :--- | :--- | :---: | :--- | :---: |
| **Low-End** | Helio G36 / G37, Unisoc SC9863A, Snapdragon 439<br>*(PowerVR GE8320 / Adreno 505)* | Res `40%–50%`, AA `OFF`, AF `OFF`, Fog `OFF`, Fast Effects `ON`, Frame Skip `ON` | **35–50 FPS** | Res `60%`, AA `OFF`, AF `OFF`, Fog `ON`, Fast Effects `ON` | **25–35 FPS** |
| **Entry-Level** *(Tested)* | **Infinix Smart 10** (Unisoc T7250 / **Mali-G57**), Helio G85/G88, Snapdragon 680<br>*(Mali-G57 MC1 / Mali-G52 MC2 / Adreno 610)* | Res `65%–75%`, AA `OFF`, AF `OFF`, Fog `ON`, Fast Effects `ON` | **60 FPS (Locked)** | Res `85%–100%` (720p), AA `OFF`, AF `2X`–`4X`, Fog `OFF`/`ON`, Fast Effects `ON` | **50–60 FPS** |
| **Mid-Range** | Snapdragon 778G / 7s Gen 2, Dimensity 7050 / 8100, Helio G99<br>*(Adreno 642L / Mali-G57 MC2 / Mali-G68)* | Res `100%` (1080p), AA `OFF`, AF `4X`, Fast Effects `ON` | **60 FPS (Locked)** | Res `100%–125%` (1080p), AA `SMAA` or `MSAA 2X`, AF `8X`, Fast Effects `ON` | **55–60 FPS** |
| **Flagship** | Snapdragon 8 Gen 2 / 3 / Elite, Dimensity 9200 / 9300 / 9400<br>*(Adreno 740+ / Immortalis-G715+)* | Res `100%`, AA `SMAA`, AF `16X`, Fast Effects `OFF` | **60 FPS (Locked)** | Res `150%–200%` (1440p–4K internal), AA `MSAA 4X`, AF `16X`, HDR `ON`, Fast Effects `OFF` | **60 FPS (Locked)** |

> [!TIP]
> **Best 60 FPS Tuning for Entry-Level / Mali-G57 Devices (e.g. Infinix Smart 10):**
> 1. Keep **Fast Effects (1× Blur)** = **ON** (saves off-screen fill-rate while keeping the 3D scene sharp).
> 2. Set **Anti-Aliasing** = **OFF** and **Anisotropic Filtering** = **GAME DEFAULT (OFF)** or **2X**.
> 3. Turn **FOG** = **OFF** in `Settings → Graphics` for extra fragment shader headroom and cleaner long-distance visibility.
> 4. Set **Render Resolution** to **80%–100%** (with `Fast Effects ON` + TBDR clear optimization in `v0.1.14+`, 720p screens can run significantly closer to or at locked **60 FPS**).

---

## Requirements & Setup

This repository contains **source code only** and does **not** include any copyrighted game assets, binaries, or disc images. You must provide your own legally obtained copy of **Samurai Warriors (Original Xbox)**.

### Running on Android
1. Install the compiled APK on an **Android 10+ (API 29+)** `arm64-v8a` device with **Vulkan 1.1** support.
2. Place your legally dumped Xbox `.iso` (Redump or XISO) or extracted game files (`default.xbe` + data folders) into:
   ```text
   /sdcard/Samurai Warriors/
   ```
3. Launch the app and grant storage permission when prompted.

### Building from Source
1. Place your dumped `default.xbe` (SHA-1: `3a76f7049702aa8178d78588100e4448ceb916fe`) in `assets/default.xbe`.
2. Run the static recompiler (`xbe_recomp`) with `config/game.toml` to generate `generated/game/`.
3. Build the Android APK with Android SDK + NDK (r27–r30) and Gradle:
   ```bash
   ./gradlew assembleRelease
   ```

---

## Credits & Legal

- Built with [XboxXBE-Recomp](https://github.com/datfooldive) static recompilation toolchain and Android host architecture inspired by `DW5-Android`.
- **Samurai Warriors** is a trademark of **Koei Tecmo Games Co., Ltd.** This project is an independent, non-commercial technical preservation port and is not affiliated with or endorsed by Koei Tecmo or Microsoft.
