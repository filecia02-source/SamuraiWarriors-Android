# Samurai Warriors for Android (WIP)

An unofficial native Android (`arm64-v8a`) port of the original Xbox version of **Samurai Warriors**, built via static recompilation with the **XboxXBE-Recomp** SDK, Vulkan 1.1 renderer, and SDL3.

> **Disclaimer:** This repository contains **no game assets or copyrighted files**. You must provide your own legally dumped copy (`default.xbe` / `.iso`) of *Samurai Warriors* (Original Xbox).

## Requirements (Device)
- Android 10 (API 29) or newer, `arm64-v8a`
- GPU with Vulkan 1.1 support (Adreno 6xx+, Mali-G7x+, Xclipse)
- 4 GB RAM & storage for your game dump

## Game Files & Logs on Device
- Place your game dump (`.iso` or extracted `default.xbe` + data folders) in `/storage/emulated/0/SamuraiWarriors`
- Saves are stored in `/storage/emulated/0/SamuraiWarriors/hdd`
- Logs are written to `/storage/emulated/0/SamuraiWarriors/logs/sw.log`

## Building (Linux)
1. Place `default.xbe` in `assets/default.xbe`
2. Generate/update `config/game.toml` using `./out/host/xbe_symbols`
3. Run `./build.sh` to recompile `default.xbe` into `generated/game/` and assemble `app/build/outputs/apk/release/app-release.apk`

## Credits
- **XboxXBE-Recomp** by TGP482 (static recompiler & Xbox runtime SDK)
- **DW5-Android** by datfooldive & **Black-Android** by RanggaCasper (Android Vulkan/SDL3 host & touch controls)
- SDL3, glslang, toml++, Dear ImGui, VulkanMemoryAllocator
