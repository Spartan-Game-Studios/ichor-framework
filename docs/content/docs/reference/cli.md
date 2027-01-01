---
title: Command line
description: The commands of ichor.
---

Run it in the folder that has `ichor.json`.

| Command | What it does |
|---|---|
| `ichor new <dir>` | Makes an app |
| `ichor info` | Shows the app's settings and the tools on this computer |
| `ichor sync` | Writes `config.gen.blood` from `ichor.json` |
| `ichor dev` | Runs the app from source |
| `ichor build [target]` | Bundles the app into `target/ichor/<target>` |

`--release` builds with optimizations.

## Targets

| Target | On | Needs |
|---|---|---|
| `macos` | macOS, Linux | Xcode's command line tools. On Linux, [Apple's SDK, `ld64.lld` and `rcodesign`](../platforms/desktop.md#macos-apps-from-linux) |
| `linux` | Linux | |
| `windows` | Windows, macOS, Linux | Outside Windows, [Microsoft's SDK and `lld-link`](../platforms/desktop.md#windows-apps-from-macos-or-linux) |
| `ios-sim`, `ios` | macOS | Xcode |
| `android` | macOS, Linux | Android SDK and NDK, `zip` |
| `web` | macOS, Linux | A `clang` and `wasm-ld` that make [WebAssembly](../platforms/web.md) |

Without a target, `build` takes the system it runs on.

## Environment

| Variable | What it is for |
|---|---|
| `ANDROID_HOME`, `ANDROID_SDK_ROOT` | Where the Android SDK is |
| `ANDROID_NDK_HOME` | An NDK other than the newest one in the SDK |
| `JAVA_HOME` | Java 17 for signing. On macOS, Android Studio's own is found |
| `BLOOD_CC`, `BLOOD_WASM_LD` | The `clang` and `wasm-ld` for WebAssembly |
| `ICHOR_MACOS_SDK` | Apple's SDK, to build for macOS on Linux |
| `ICHOR_WINDOWS_SDK` | Microsoft's SDK, as `xwin splat` writes it, to build for Windows on another system |
| `ICHOR_SOURCE` | A Git address for `ichor new` to take Ichor from, for work on Ichor itself |
