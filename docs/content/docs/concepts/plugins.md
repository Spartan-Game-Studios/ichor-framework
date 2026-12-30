---
title: Plugins
description: Commands and state that any app can hold.
---

A plugin is a type with state and commands of its own:

```blood nocheck
pub struct Counter { count: u64 = 0 }

pub fn Counter.run(mut c: Counter, command: str) -> Result<str, ichor.Error> {
    match command {
        "add" => { c.count += 1; .Ok(std.json.encode(c.count)) }
        _ => ichor.unknown(command)
    }
}
```

The app keeps it in its state and hands it the commands that carry its name:

```blood nocheck
if ichor.plugin_command(command, "counter") is .Some(name) { return s.counter.run(name) }
```

The window calls `plugin:counter|add`, which needs the permission `counter:allow-add`. Give a plugin a
[set](./capabilities.md#sets) called `counter:default`, so that apps allow the usual commands with one name.
