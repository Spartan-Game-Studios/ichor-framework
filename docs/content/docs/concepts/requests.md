---
title: Requests
description: Ask a server, on every platform.
---

First, say in `ichor.json` which addresses a window may fetch:

```json
{
  "identifier": "api",
  "windows": ["main"],
  "fetch": ["https://api.example.com/v1/*"]
}
```

Then ask. The answer comes back as a message of yours:

```blood nocheck
impl ichor.Host<Msg> for Model {
    fn outbox(mut m: Model) -> ichor.Outbox { m.app.take_outbox() }
    fn fetched(_m: Model, move r: ichor.Response) -> Option<Msg> { .Some(Msg.Answer(move r)) }
}

// in `on`
.Load => {
    try { let _ = m.app.fetch("main", ichor.Request { url: "https://api.example.com/v1/notes" })?; } catch { e => m.said = e.message() }
}
.Answer(r) => m.said = if r.ok() { r.text() ?? "" } else { "It did not work: ${r.status} ${r.error}" }
```

`Request` also has a `method`, `headers` and a `body`. `App.fetch` gives back a number, and the `Response` has it as `id`, so that you can
tell several answers apart. `status` is 0 when no answer came, and then `error` has the system's reason.

`ichor new` writes the `impl` for you. An app needs it even without requests, because the host also gets its
[fonts and images](./assets.md) there.

## The same rules everywhere

- In a pattern, `*` stands for any run of characters. In the host it does not reach into the path.
- A redirect is an error, because it could lead to an address that is not allowed.
- No cookies are kept or sent outside a browser.
- Outside a browser, an answer of more than 64 MB is an error, and so is a server that says nothing for 60 seconds.
- An address that starts with `/` works only [in a browser](../platforms/web.md#requests).

## What carries them

| Platform | Through |
|---|---|
| macOS, iOS | `NSURLSession` |
| Windows | WinHTTP |
| Linux | `libcurl.so.4`, which has to be installed. Without it, every request fails and says so |
| Android | `HttpURLConnection` |
| Web | `fetch` |

Each checks certificates the way its system does. The command line asks Android for the network only when `ichor.json` has addresses for it,
and allows plain `http://` on Android and Apple's systems only when a pattern has it.
