---
title: Files and dialogs
description: Keep an app's own files, and let people open and save theirs.
---

An app has a folder of its own for what it remembers. Files that belong to the person come and go through the system's dialogs. Both work
the same on every platform.

First, say in `ichor.json` what a window may do:

```json
{
  "identifier": "main",
  "windows": ["main"],
  "permissions": ["fs:allow-read", "fs:allow-write", "dialog:default"]
}
```

Then ask. The answer comes back as a message of yours, through the same `ichor.Host` as [requests](./requests.md):

```blood nocheck
impl ichor.Host<Msg> for Model {
    fn outbox(mut m: Model) -> ichor.Outbox { m.app.take_outbox() }
    fn fetched(_m: Model, move _r: ichor.Response) -> Option<Msg> { .None }
    fn answered(_m: Model, move a: ichor.FileAnswer) -> Option<Msg> { .Some(Msg.Answer(move a)) }
}

// in `on`
.Save => m.saving = m.app.write_file("main", "notes.json", std.bytes.of_str(text))?
.Open => m.opening = m.app.open_dialog("main", ["txt", "md"])?
.Answer(a) => {
    if a.id == m.opening && a.ok() { m.text = a.text() ?? "" }
    if !a.error.is_empty() { m.said = a.error.clone() }
}
```

[`examples/notes`](https://github.com/Spartan-Game-Studios/ichor-framework/tree/main/examples/notes) is a whole app that does this.

## The app's own files

| Call | Permission | The answer has |
|---|---|---|
| `read_file(window, name)` | `fs:allow-read` | `bytes`, and `text()` when they are UTF-8 |
| `write_file(window, name, bytes)` | `fs:allow-write` | |
| `remove_file(window, name)` | `fs:allow-remove` | |
| `list_files(window, folder)` | `fs:allow-list` | `names`, where a folder ends with `/`. `""` is the app's whole folder |

`fs:default` allows all four.

- A name is relative, such as `notes/today.txt`. Folders are made when they are needed.
- A name that some system cannot use is refused everywhere: `..`, a leading dot, `\ : * ? " < > |`, and Windows' own, such as `con`.
- `A.txt` and `a.txt` are one file on some systems and two on others, so do not use both.
- A file is replaced as a whole. If the app stops half way, the old one is still there.
- `missing` says that there is no such file, which is normal at the first start.
- A file has at most 64 MB.

| Platform | The folder |
|---|---|
| macOS, iOS | `Library/Application Support/<identifier>` |
| Linux | `$XDG_DATA_HOME/<identifier>`, or `~/.local/share/<identifier>` |
| Windows | `%APPDATA%\<identifier>` |
| Android | The app's own storage, which goes when the app is removed |
| Web | IndexedDB, for the address of the page. It goes when the person clears the site's data |

> [!WARNING]
> The files are not encrypted. Do not keep passwords or keys in them.

## Dialogs

| Call | Permission | The answer has |
|---|---|---|
| `open_dialog(window, extensions)` | `dialog:allow-open` | `name` and `bytes` of the file. No extensions allow every file |
| `save_dialog(window, name, bytes)` | `dialog:allow-save` | `name`, which the person may have changed |

`dialog:default` allows both. `cancelled` says that the person closed the dialog.

An app gets what is in a file and not where it is, because a phone and a browser have no path to give. To save the same file again, ask again.

| Platform | The dialog |
|---|---|
| macOS | `NSOpenPanel` and `NSSavePanel`, on the window |
| Windows | `GetOpenFileNameW` and `GetSaveFileNameW` |
| Linux | The desktop's own, through `xdg-desktop-portal`. Without it the answer is an error that says so |
| iOS | `UIDocumentPickerViewController` |
| Android | The system's file picker. It goes by kinds of file, so it may also offer others than your extensions |
| Web | The browser's. Saving is a download: the browser does not tell whether the person kept it, so the answer is always `ok` |

In a browser, call `open_dialog` straight from a click. Later, the browser does not open it.
