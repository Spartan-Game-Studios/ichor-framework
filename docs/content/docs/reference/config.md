---
title: ichor.json
description: Every setting of an app.
---

```json
{
  "productName": "Olympus",
  "version": "0.1.0",
  "identifier": "com.example.olympus",
  "build": { "entry": "olympus.main" },
  "app": {
    "windows": [{ "label": "main", "title": "Olympus", "width": 800, "height": 600 }],
    "capabilities": [{ "identifier": "main", "windows": ["main"], "permissions": ["allow-greet"] }]
  }
}
```

A name that Ichor does not know is an error, so a misspelling does not go unnoticed. After a change, `ichor sync`, `dev` and `build` write
the settings into `config.gen.blood`.

| Setting | Default | What it is |
|---|---|---|
| `productName` | needed | The name people see, and of the bundle's file |
| `version` | `0.1.0` | Three numbers from 0 to 999 |
| `identifier` | needed | A reverse domain name, with letters, digits and dots |
| `build.entry` | needed to run and build | The namespace that has `main`, such as `olympus.main` |
| `app.windows[].label` | `main` | The window's name in capabilities and events. Each is used once |
| `app.windows[].title` | `Ichor app` | The text in the title bar |
| `app.windows[].width`, `height` | `800`, `600` | The size on a desktop |
| `app.capabilities` | none | [Which window may do what](../concepts/capabilities.md) |
| `app.capabilities[].fetch` | none | [Addresses the windows may fetch](../concepts/requests.md) |
| `assets.fonts`, `assets.images` | none | [Files with a name](../concepts/assets.md), each `{ "name", "file" }` |
| `bundle.category` | `public.app-category.developer-tools` | The category on macOS |
| `bundle.copyright` | empty | The copyright line on macOS |
| `bundle.icon` | none | An `.icns` file, for macOS |
