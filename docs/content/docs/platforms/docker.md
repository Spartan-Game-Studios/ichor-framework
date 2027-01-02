---
title: Builder image
description: A Docker image that builds Ichor apps for every platform but iOS.
---

The image has `ichor`, Blood, LLVM 19 and what else a build needs, on Ubuntu 24.04 for x86-64. It builds for Linux, Windows, macOS,
Android and the web, on your computer or in CI. iOS apps need a Mac.

## Get it

It is on Docker Hub as [`archdruid/ichor-builder`](https://hub.docker.com/r/archdruid/ichor-builder).

```sh
docker pull --platform linux/amd64 archdruid/ichor-builder:0.4.1
```

Each tag is the version of Ichor in it, so use the one that your app has in `package.blood`. The first is `0.3.0`, there is none for 0.4.0, and `latest` is the newest.

To build the image yourself, from a copy of Ichor:

```sh
git clone https://github.com/Spartan-Game-Studios/ichor-framework
cd ichor-framework
docker build --platform linux/amd64 -f docker/builder/Dockerfile -t ichor-builder .
```

## Build an app

Run it in the folder that has `ichor.json`. The app ends up in `target/ichor`, as always.

```sh
docker run --rm --platform linux/amd64 --user "$(id -u):$(id -g)" \
  -v "$PWD:/app" -v ichor-sdks:/sdks -v ichor-cache:/home/ichor/.cache \
  archdruid/ichor-builder:0.4.1 ichor build linux
```

| Mount | What it is for |
|---|---|
| `/app` | Your app. If it is part of a larger Blood workspace, mount all of that and add `-w /app/path/to/the/app` |
| `/sdks` | The SDKs below, in a volume that stays |
| `/home/ichor/.cache` | What Blood has built before, so that the next build is quick |

`linux` and `web` work right away. The others need an SDK that the image may not have in it.

## Add the SDKs

Read the terms of each first. `--accept-license` says that you accept them.

| Target | How to add its SDK | Terms |
|---|---|---|
| `android` | `ichor-sdk android --accept-license` | [Google's](https://developer.android.com/studio/terms) |
| `windows` | `ichor-sdk windows --accept-license` | [Microsoft's](https://go.microsoft.com/fwlink/?LinkId=2086102) |
| `macos` | Mount it yourself: `-v /path/to/MacOSX15.4.sdk:/sdks/macos:ro` | [Apple's, and where the SDK is](desktop.md#macos-apps-from-linux) |

```sh
docker run --rm --platform linux/amd64 --user "$(id -u):$(id -g)" \
  -v ichor-sdks:/sdks archdruid/ichor-builder:0.4.1 ichor-sdk windows --accept-license
```

> [!WARNING]
> Do not publish an image that has one of these SDKs in it. Keep them in a volume, or in an image that only you can get.

## Good to know

- The image is for x86-64, because Google has no Android NDK for ARM Linux. On a Mac with Apple silicon it works, but slowly.
- `ichor dev` is of no use in it, as there is no screen.
- The Android app is signed with a debug key that `ichor-sdk` makes and keeps in `/sdks/android`.
- If a build stops with `errno 11`, Blood's cache remembers files that are gone. Start with a new one: `docker volume rm ichor-cache`.
