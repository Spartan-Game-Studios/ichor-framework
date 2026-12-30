---
title: Interface
description: SerumUI components in Ichor's gold and blood.
---

The window implements `ui.App` from Blood's `ui` package. Components come from
[SerumUI](https://serumui.pages.dev/site/), which takes a palette, and `ichor.ui` has one:

```blood nocheck
let p = ichor.ui.palette(.Dark)
let root = v.style(ui.Style { bg: .Some(p.bg), pad: ichor.ui.window_pad(m.app.platform, 20.0) })
v.col("root", ui.Box { h: .Fill, gap: 16.0, style: root }) { mut v =>
    serumui.components.card(mut v, "greet", "Commands", "The window asks.", p) { mut v =>
        ichor.ui.gold_button(mut v, "greet", "Greet", .Greet)
        serumui.components.button(mut v, "add", "Add one", serumui.components.ButtonSpec { kind: .Primary }, p, .Add)
    }
}
```

## Gold and blood

| Color | Dark | Light | For |
|---|---|---|---|
| Blood | `#c9303c` | `#a81c2b` | SerumUI's accent: primary buttons, with white text |
| Gold | `#f7d774` | `#7a5600` | Links, and what is chosen |
| Gold ground | `#e0ab2f` | `#e0ab2f` | `gold_button`: the one most important action, with dark text |

White text on gold cannot be read, and SerumUI writes white on its accent. That is why blood is the accent. The tests of `ichor.ui`
measure the contrast of the pairs of text and ground.

## Room at the top

`window_pad` keeps content out from under the three window buttons of macOS. On phones the host already does that.
