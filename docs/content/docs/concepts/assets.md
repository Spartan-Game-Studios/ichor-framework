---
title: Fonts and images
description: Ship your own, and show images that arrive while the app runs.
---

Put the files in the folder `assets` and give each a name in `ichor.json`:

```json
"assets": {
  "fonts": [{ "name": "title", "file": "assets/EBGaramond-SemiBold.ttf" }],
  "images": [{ "name": "drop", "file": "assets/drop.png" }]
}
```

`ichor build` puts them into the app on every platform, and stops if one is missing. Then use them by name:

```blood nocheck
let title = v.style(ui.Style { font: ui.Font.sized(32.0, m.app.font("title")) })
v.text("title", "Ichor", title)
ichor.ui.image(mut v, "drop", ui.Size { w: 32.0, h: 32.0 }, m.app.image("drop"))
```

A name that is not in the settings gives the system's font, or no image. The image is stretched to the size you give.

## Images that arrive later

`App.add_image` takes the bytes of a file, for example from [a request](./requests.md), and gives back a number to draw:

```blood nocheck
m.avatar = m.app.add_image(r.body.clone())?
```

`App.remove_image` forgets it again, and its number can then be given to another image.

## What works

- Fonts are `.ttf` or `.otf`. Each file is one weight.
- Images are PNG, JPEG, GIF or WebP. Of a GIF, only one picture is shown.
- Blood's Android host has room for 16 MB of pixels, about four images of 1024 by 1024. Ichor makes an image smaller when it does not fit.
- File names have only letters, digits, `.`, `-` and `_`.

> [!NOTE]
> A font has a license too. Ship its text with your app if it asks for that, as the Open Font License does.
