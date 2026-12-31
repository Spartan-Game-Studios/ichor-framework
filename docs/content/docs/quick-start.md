---
title: Quick start
description: Make an app, run it, and bundle it.
---

:::steps
### Install Blood

Ichor 0.1 is written for Blood 0.0.28. Install it from [blood-lang.org](https://blood-lang.org/) and check:

```sh
blood --version
```

### Build the command line

```sh
git clone https://github.com/Spartan-Game-Studios/ichor-framework
cd ichor-framework
blood build ichor.cli.main --release -o ichor
```

Put the file `ichor` in a folder on your `PATH`. `ichor info` shows which tools it finds.

### Make an app

```sh
ichor new olympus
cd olympus
blood pkg lock
ichor dev
```

A window opens with one gold button.

### Bundle it

```sh
ichor build --release
```

The result is in `target/ichor/`, in a folder with the name of the platform. [Other targets](./reference/cli.md#targets) need their SDK.
:::

## What is in the folder

| File | What it is |
|---|---|
| `ichor.json` | [The settings](./reference/config.md) |
| `window.blood` | The state, its commands, and the window |
| `main.blood` | Opens the window on a desktop |
| `config.gen.blood` | `ichor.json` as Blood source, written by the command line. Commit it |
| `package.blood`, `workspace.blood` | What Blood needs to build it |
| `gen/` | Phone hosts, there only during a build |
