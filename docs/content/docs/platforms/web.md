---
title: Web
description: Build a page, and what a browser changes.
---

The app's own code runs in the page, as WebAssembly. There is no server part.

```sh
ichor build web --release
python3 -m http.server -d target/ichor/web
```

The folder `target/ichor/web` is the whole app, and any web host can serve it. Opening `index.html` from the disk does not work, because
browsers load modules only from a server.

On a Mac you need a compiler that makes WebAssembly, which Apple's does not. Ichor finds Homebrew's (`brew install llvm lld`) and the one in
an Android NDK. `BLOOD_CC` and `BLOOD_WASM_LD` name another `clang` and `wasm-ld`.

## An app from before this version

- In `package.blood`, add `ichor.native` (`packages/native`, with `allow_ffi: true`) and `ichor.web` (`packages/web`) to the `deps`, with the
  same source as `ichor.ios`. Add `allow_ffi: true` to `ichor.ios` and `ichor.android`.
- In `window.blood`, write [`ichor.Host`](../concepts/requests.md) for your model.
- In `main.blood`, open the window with `ichor.native.run`. `ichor new` in an empty folder shows how.

## Requests

[Requests](../concepts/requests.md) go through JavaScript's `fetch`, so the browser's rules count too: another server has to allow your page
with CORS. An address that starts with `/` is on the server that the page came from.

## How it works

Blood's own [`ui.web`](https://github.com/anomalyco/blood/tree/v0.0.28/pkg/ui/web) draws the page with WebGPU, or on a 2D canvas in a browser
without it. Text fields and buttons are also real HTML elements, for typing and for screen readers.

`ichor build` changes a few places in Blood's host: the app can call JavaScript, images and your own fonts are drawn, labels are as wide as the browser draws them, and long text
goes over several lines. It knows the host of Blood 0.0.28 and stops at another.

`ichor.js` has the functions that the app imports: `ichor_fetch`, `ichor_file`, `ichor_image` and `ichor_measure`. The app exports `ichor_fetched` and
`ichor_answered` for the answers.

## What is missing

These come from Blood's host:

- Icons are not drawn.
- A finger does not scroll.
- Shortcuts with Ctrl, Cmd or Alt do not reach the app.
- `ui.canvas` triangles and editors with several lines do not work.
