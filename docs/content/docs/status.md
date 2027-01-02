---
title: Status
description: What has been tested, on which platform, and what has not.
---

Ichor is 0.4, on a language that is itself before its first stable release. Expect both to change.

| Platform | Builds | Run and used | How |
|---|---|---|---|
| macOS 26, Apple silicon | Yes | Yes | The example, on a computer |
| iOS 26.5 | Yes | Yes | The example, in the Simulator. Not on a device |
| Android 15 | Yes | Yes | The example, in an emulator on arm64. Not on a device |
| Web | Yes | Yes | The example, in Chromium with WebGPU and with a 2D canvas. Not in Safari, Firefox or on a phone |
| Linux (Ubuntu 24.04, x86-64) | Yes | Started, not used by hand | The example, in CI on a virtual display |
| Windows Server 2025, x86-64 | Yes | Yes | The example, in CI, with the mouse and keyboard. Not on Windows 10 or 11 |

"Used" means typing into the field, a command that is allowed, one that is refused, and a plugin whose answer comes back as
an event.

## Installers

| Platform | What was tried |
|---|---|
| macOS | The disk image opened, and the app in it run on the computer that made it |
| Windows | In CI on Windows Server 2025: installed, opened from the Start menu, not replaced while open, replaced, uninstalled |
| Debian 13, Ubuntu 24.04 | In containers without anything for it: installed, started on a virtual display, removed |

## Fonts, images and requests

| Platform | What was tried |
|---|---|
| macOS, iOS Simulator, Android emulator, Chromium | The example with its own font and image, a request to GitHub, and the image that came back |
| Windows | The example with its own font and image, a request to GitHub, and the image that came back, in CI |
| Linux | Nothing yet. CI sends requests to a server that answers wrong on purpose, and starts the example |

## Files and dialogs

| Platform | The app's own files | Dialogs |
|---|---|---|
| iOS Simulator, Android emulator | The notes example, also after a restart | The system's: a file saved, one opened, and one closed |
| Chromium | The notes example, also after a reload | The calls to the browser, with its own dialog replaced by the test |
| macOS | The check in `packages/native/check` | The system's panels, saved and closed by a test. Picking a file by hand has not been tried |
| Linux | The same check | Against a stand-in for the desktop's portal, not a real desktop |
| Windows | The same check and the notes example, also after a restart, in CI on Windows Server 2025 | The system's: a file saved, one opened, and one closed |

On macOS the example ran without a window for this and drew into a file.

"Started" means that the app opened and kept running. In CI that is for eight seconds, and nobody has looked at the window on Linux.
