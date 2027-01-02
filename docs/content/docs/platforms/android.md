---
title: Android
description: Build an APK, and what the SDK needs to have.
---

You need the Android SDK with a platform, the build tools and the NDK. Ichor takes the newest of each from `ANDROID_HOME`, or from
the place where Android Studio puts it.

```sh
ichor build android
adb install "target/ichor/android/My App.apk"
```

The APK is for `arm64-v8a` and Android 9 or later. A build without `--release` is signed with the debug key that Android Studio makes. One
with `--release` is not signed: use `apksigner` and your own key.

## How it works

The app becomes `libapp.so` inside a `NativeActivity`, drawn with Vulkan. There is no Gradle, and no Java of yours to write. Ichor brings
one small class, `IchorActivity`, because only Java can receive the answer of [a file dialog](../concepts/files.md).

## System bars, camera and keyboard

Ichor draws your app in the part of the window that they leave free, and again when that changes: after the phone turns, or when the
keyboard opens. What is behind the bars stays black.
