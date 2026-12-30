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
| Linux | Compiles, not linked yet | Not yet | Cross-compiled from macOS. CI is set up to build and start it |
| Windows | Compiles, not linked yet | Not yet | Cross-compiled from macOS. CI is set up to build and start it |

"Used" means typing into the field, a command that is allowed, one that is refused, and a plugin whose answer comes back as
an event.
