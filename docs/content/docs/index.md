---
title: What Ichor is
description: Tauri's application layer, ported to Blood and drawn natively.
---

Ichor is a framework for apps written in [Blood](https://blood-lang.org/). It takes its model from
[Tauri](https://tauri.app/): a settings file, commands that a window calls, capabilities that say which window may call
what, events, plugins, and a command line that bundles the result.

In Greek myth, ichor is the golden fluid in the veins of the gods.

> [!IMPORTANT]
> Ichor has no webview. Blood has no binding to one, and it has a UI package that draws on every platform Ichor aims for.
> So the window is written in Blood too, and an existing HTML frontend does not run in it.

## The parts

| Package | What it does | In Tauri |
|---|---|---|
| `ichor` | Settings, commands, capabilities, events | `tauri` |
| `ichor.ui` | The palette, the gold button, window insets | (none) |
| `ichor.ios`, `ichor.android` | Run the app inside a phone's host | `tauri` and `wry` on mobile |
| `ichor.native` | Opens the window on a desktop. Requests, fonts and images outside a browser | `tao`, `tauri-plugin-http` |
| `ichor.web` | Measures text for the app in a page | |
| `ichor.cli` | Makes, runs and bundles apps | `tauri-cli`, `tauri-bundler` |

Components come from [SerumUI](https://serumui.pages.dev/site/), drawing and input from Blood's own `ui` package.

## Next

:::cards
::card[Make an app](./quick-start.md)
From nothing to a window.
::card[Coming from Tauri](./from-tauri.md)
What has the same name, and what is missing.
::card[Status](./status.md)
What has been tested, and where.
:::
