---
title: macOS, Linux and Windows
description: What ichor build makes on a desktop, and what it needs.
---

Each desktop app is built on its own system.

| System | `ichor build` makes | Needs |
|---|---|---|
| macOS 15 or later | `Name.app`, signed for this computer only | Xcode or its command line tools |
| Linux | A folder with `bin/app`, `share/app` and a `.desktop` file | What Blood's `ui` package links |
| Windows | A folder with `Name.exe` and `assets` | What Blood's `ui` package links |

`bundle.icon` in [the settings](../reference/config.md) is for macOS.

> [!NOTE]
> To give a macOS app to others, sign it with a Developer ID and have Apple notarize it. Ichor does neither.
> [Status](../status.md) says what has been tested on Linux and Windows.
