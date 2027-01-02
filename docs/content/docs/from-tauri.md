---
title: Coming from Tauri
description: What has the same name in Ichor, what is different, and what there is not.
---

The names are kept where the meaning is the same. Ichor is a port of the ideas, and shares no code with Tauri.

## What is called what

| Tauri | Ichor |
|---|---|
| `tauri.conf.json` | [`ichor.json`](./reference/config.md), with the same names for what both have |
| `#[tauri::command]` | A branch in [`ichor.Commands.run`](./concepts/commands.md) |
| `invoke('greet', …)` | `app.invoke("main", "greet", payload)` |
| `tauri::State` | The fields of your own state |
| Capabilities, `allow-greet`, `notes:default` | [The same](./concepts/capabilities.md) |
| `emit`, `emit_to`, `listen` | [The same](./concepts/events.md) |
| `plugin:notes\|save` | [The same](./concepts/plugins.md) |
| The `fs` and `dialog` plugins | [`app.read_file`, `app.open_dialog` and others](./concepts/files.md), allowed by `fs:…` and `dialog:…` |
| `tauri dev`, `tauri build` | [`ichor dev`, `ichor build`](./reference/cli.md) |
| `src-tauri/gen` | `gen/`, made for a build and removed after it |

## What is different

**The window is Blood, not HTML.** It is an implementation of `ui.App`, with `draw` and `on`. There is no JavaScript, no
bundler and no second process.

**Capabilities are a check, not a wall.** In Tauri the webview is untrusted, and capabilities stand between it and your code. In
Ichor the window and the commands are one program. Capabilities keep an honest window to what it was given, and make that
readable in one file. They cannot hold back code that calls your functions directly.

**Commands are one trait.** Blood does not store functions in values that a phone keeps between calls, so there is no table to register
them in.

## What there is not

- A webview, and with it custom protocols, a content security policy and the isolation pattern
- More than one open window. `ichor.json` can name several, and the starter opens the one called `main`
- A tray, menus, global shortcuts, an updater and sidecars
- Most of Tauri's official plugins, such as `notification`, `store` and `shell`. [`fs` and `dialog`](./concepts/files.md) are there, with
  fewer commands and only the app's own folder
- Installers: no `.dmg`, `.msi`, `.deb` or AppImage, and no signing for stores
