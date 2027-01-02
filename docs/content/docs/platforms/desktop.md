---
title: macOS, Linux and Windows
description: What ichor build makes on a desktop, and what it needs.
---

Each desktop app is built on its own system. A Windows app can also be [built on macOS or Linux](#windows-apps-from-macos-or-linux),
and a macOS app [on Linux](#macos-apps-from-linux). The [builder image](docker.md) has the tools for both.

| System | `ichor build` makes | Needs |
|---|---|---|
| macOS 15 or later | `Name.app`, signed for this computer only | Xcode or its command line tools |
| Linux | A folder with `bin/app`, `lib`, `share/app` and a `.desktop` file | What Blood's `ui` package links |
| Windows | A folder with `Name.exe` and `assets` | What Blood's `ui` package links |

`bundle.icon` in [the settings](../reference/config.md) is for macOS.

> [!NOTE]
> To give a macOS app to others, sign it with a Developer ID and have Apple notarize it. Ichor does neither.
> [Status](../status.md) says what has been tested on Linux and Windows.

## Windows apps from macOS or Linux

This needs LLVM's `clang` and `lld-link`, and Microsoft's headers and libraries. [xwin](https://github.com/Jake-Shadle/xwin) fetches those from
Microsoft, about 80 MB. Its `--accept-license` says that you accept
[Microsoft's terms](https://go.microsoft.com/fwlink/?LinkId=2086102), so read them first.

```sh
brew install lld xwin
xwin --accept-license splat --output ~/windows-sdk
export ICHOR_WINDOWS_SDK=~/windows-sdk
ichor build windows
```

On Linux, take `lld` and `clang` from your distribution. The app is for x86-64. This proves that it builds, so still start it on Windows
before you ship it.

## macOS apps from Linux

This needs LLVM's `clang` and `ld64.lld` (version 19 or later), [rcodesign](https://github.com/indygreg/apple-platform-rs) to sign the app, and
Apple's SDK for macOS 15 or later. Apple does not offer that SDK by itself. It is part of Xcode and its command line tools, in
`/Library/Developer/CommandLineTools/SDKs`.

> [!WARNING]
> Apple's licence says where you may use its SDK. Read it first, and do not publish the SDK or an image that has it.

```sh
export ICHOR_MACOS_SDK=~/MacOSX15.4.sdk
ichor build macos
```

The app is for Apple silicon and signed without an identity. This proves that it builds, so still start it on a Mac.

## A macOS disk image

```sh
ichor build macos --release --installer
```

On macOS this makes `target/ichor/macos-installer/Name 0.1.0.dmg`, with the app and a link to the Applications folder to drag it to.
The app in it is signed for this computer only, so macOS stops it on others until you sign it and have Apple notarize it.

## A Debian package

```sh
ichor build linux --release --installer
```

This makes `target/ichor/linux-installer/com.example.name_0.1.0_amd64.deb` for Debian, Ubuntu and what comes from them. It needs `dpkg-dev`.
The package names the system's libraries that the app needs. They are at least as new as those of the computer that builds it, so build
on the oldest system that you support.

The app brings `libwgpu_native.so` along, which Blood's `ui` draws with and no Linux has. [wgpu-native](https://github.com/gfx-rs/wgpu-native)
is under the MIT and Apache 2.0 licences, which ask you to pass on their text.

## A Windows installer

```sh
ichor build windows --release --installer
```

This makes `target/ichor/windows-installer/Name 0.1.0 Setup.exe` with [NSIS](https://nsis.sourceforge.io), on any desktop system. Get it with
`brew install makensis`, `apt install nsis` or its own installer on Windows.

It installs the app for the person who starts it, without an administrator, adds it to the Start menu and to Windows' list of apps,
and replaces an older version. Uninstalling takes away what was installed. [Files that the app has written](../concepts/files.md) stay.
`Setup.exe /S` asks nothing.

The app's icon comes from its `package.blood`:

```blood
    windows: Windows { icon: "icon.ico" }
```

## Before you ship a Windows app

The app needs only what Windows comes with. The part of Microsoft's Visual C++ runtime that is not in Windows is inside the app.

It opens no console window, so nobody sees what it prints.

It is not signed, so Windows warns people who download it. Sign it with your own certificate.
