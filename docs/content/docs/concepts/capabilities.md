---
title: Capabilities
description: Which window may run which command.
---

Nothing is allowed until `ichor.json` says so:

```json
{
  "identifier": "main",
  "description": "What the main window may do.",
  "windows": ["main", "settings-*"],
  "permissions": ["allow-greet", "notes:default"],
  "platforms": ["macos", "linux", "windows"]
}
```

## Names of permissions

| Command | Allowed by | Denied by |
|---|---|---|
| `greet` | `allow-greet` | `deny-greet` |
| `plugin:notes\|save` | `notes:allow-save` | `notes:deny-save` |

A denial wins over every permission that allows the same command, also from another capability.

Ichor brings `fs:…` and `dialog:…` for [files and dialogs](./files.md).

## Which windows, which platforms

`windows` has the labels of windows, where `*` stands for any run of characters. `platforms` has `macos`, `linux`, `windows`, `ios`,
`android` or `web`. Without it, the capability counts on all of them.

## Addresses

`fetch` has the addresses that the windows may [ask for](./requests.md). Without it, they may ask for none.

## Sets

A set is a name for several permissions, which [plugins](./plugins.md) use for their defaults:

```blood nocheck
app.permission_set(ichor.PermissionSet { identifier: "notes:default", permissions: ["notes:allow-save"] })?
```

> [!WARNING]
> The window and the commands are one program. This is a check inside it, and [not the wall](../from-tauri.md#what-is-different) that
> Tauri has around a webview.
