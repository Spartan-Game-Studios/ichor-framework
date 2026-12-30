---
title: Events
description: How the app tells its windows that something happened.
---

A window gets the events it listens for:

```blood nocheck
app.listen("main", "counted")
app.emit("counted", "3")
```

Events wait until the window takes them, oldest first. `on` is a good place for it:

```blood nocheck
for e in m.app.take_events("main") {
    if e.name == "counted" { m.count = e.payload.clone() }
}
```

| Function | What it does |
|---|---|
| `listen(window, event)` | From now on the window gets the event. Asking twice changes nothing |
| `unlisten(window, event)` | The window no longer gets it |
| `emit(event, payload)` | Sends to every window that listens |
| `emit_to(window, event, payload)` | Sends to one window, if it listens |
| `take_events(window)` | Takes what waits for a window |

The payload is JSON.
