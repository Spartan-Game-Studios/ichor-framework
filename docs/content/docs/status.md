---
title: Status
description: What has been tested, on which platform, and what has not.
---

Ichor is 0.1, on a language that is itself before its first stable release. Expect both to change.

| Platform | Builds | Run and used | How |
|---|---|---|---|
| macOS 26, Apple silicon | Yes | Started, not used by hand | The example, on a computer |
| iOS 26.5 | Yes | Yes | The example, in the Simulator. Not on a device |
| Android 15 | Yes | Yes | The example, in an emulator on arm64. Not on a device |
| Linux (Ubuntu 24.04, x86-64) | Yes | Started, not used by hand | The example, in CI on a virtual display |
| Windows Server 2025, x86-64 | Yes | Started, not used by hand | The example, in CI |

"Used" means typing into the field, a command that is allowed, one that is refused, and a plugin whose answer comes back as
an event.

"Started" means that the app opened and kept running. In CI that is for eight seconds, and nobody has looked at the window there.
