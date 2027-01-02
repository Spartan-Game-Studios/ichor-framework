---
title: Interface
description: SerumUI components, in SerumUI's theme or your own.
---

The window implements `ui.App` from Blood's `ui` package. Components come from
[SerumUI](https://serumui.pages.dev/site/), which take a palette. `ichor.ui.palette` is SerumUI's default theme, dark or light:

```blood nocheck
let p = ichor.ui.palette(.Dark)
let root = v.style(ui.Style { bg: .Some(p.bg), pad: ichor.ui.window_pad(m.app.platform, 20.0) })
v.col("root", ui.Box { h: .Fill, gap: 16.0, style: root }) { mut v =>
    serumui.components.card(mut v, "greet", "Commands", "The window asks.", p) { mut v =>
        serumui.components.button(mut v, "greet", "Greet", serumui.components.ButtonSpec { kind: .Primary }, p, .Greet)
    }
}
```

## Other colors

SerumUI has more themes, which it calls packs: `SlateLab`, `Ember`, `HighContrast` and `PlasmaNord`. They are dark only:

```blood nocheck
let p = serumui.palette(.Dark, .Ember)
```

A palette is a struct of colors, so you can also fill in your own `serumui.Palette`. Keep the accent dark enough for white
text, because SerumUI writes white on it.

`.Dark` and `.Light` are your app's choice. Ichor does not follow the system's setting by itself.

## Gold and blood

Ichor's own colors, the ones of this website, are in `ichor.ui.gold_palette`:

| Color | Dark | Light | For |
|---|---|---|---|
| Blood | `#c9303c` | `#a81c2b` | SerumUI's accent: primary buttons, with white text |
| Gold | `#f7d774` | `#7a5600` | Links, and what is chosen |
| Gold ground | `#e0ab2f` | `#e0ab2f` | `gold_button`: the one most important action, with dark text |

White text on gold cannot be read. That is why blood is the accent. The tests of `ichor.ui`
measure the contrast of the pairs of text and ground.

## Room at the top

`window_pad` keeps content out from under the three window buttons of macOS. On phones the host already does that.
