---
title: Commands
description: How a window asks the app for something.
---

A command has a name, takes JSON and answers with JSON. Your state implements `ichor.Commands`:

```blood nocheck
pub struct State { greeted: u64 = 0 }

impl ichor.Commands for State {
    fn run(mut s: State, command: str, payload: str) -> Result<str, ichor.Error> {
        match command {
            "greet" => {
                let name = std.json.decode<str>(payload) ?? ""
                if name.is_empty() { return .Err(ichor.Error.Failed { message: "Write a name first." }) }
                s.greeted += 1
                .Ok(std.json.encode("Hello, $name."))
            }
            _ => ichor.unknown(command)
        }
    }
}
```

The window calls it through the app, and says which window it is:

```blood nocheck
let answer = m.app.invoke("main", "greet", std.json.encode(m.name))?
```

## What can go wrong

`invoke` fails with an `ichor.Error`. `message()` makes a line for a person out of each.

| Error | When |
|---|---|
| `UnknownWindow` | No window in `ichor.json` has that label |
| `Denied` | No [capability](./capabilities.md) gives the window the permission. Names the permission that is missing |
| `UnknownCommand` | The command is allowed, and `run` does not know it |
| `Failed` | Your command said no |

A window without the permission gets `Denied` for a command that does not exist too, so it cannot find out which ones do.
