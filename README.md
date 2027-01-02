# Ichor

Ichor ports the application layer of [Tauri](https://tauri.app/) to the [Blood](https://blood-lang.org/) language: one app for macOS,
Windows, Linux, iOS, Android and the web, with a settings file, commands, capabilities, events, plugins and a command line that bundles it.

In Greek myth, ichor is the golden fluid in the veins of the gods.

**Documentation: [ichor-framework.com](https://ichor-framework.com)**

> Ichor has no webview. The window is written in Blood and drawn natively, with [SerumUI](https://serumui.pages.dev/site/)
> components. [Coming from Tauri](docs/content/docs/from-tauri.md) says what that changes.

## Try it

You need Blood 0.0.28.

```sh
git clone https://github.com/Spartan-Game-Studios/ichor-framework
cd ichor-framework
blood build ichor.cli.main --release -o ichor
cd examples/hello
../../ichor dev
```

## What is here

| Folder | What it is |
|---|---|
| `packages/core` | `ichor`: settings, commands, capabilities, events |
| `packages/ui` | `ichor.ui`: SerumUI's theme for apps, window insets, images |
| `packages/ios`, `packages/android` | Run an app inside a phone's host |
| `packages/native` | `ichor.native`: the desktop window, and requests, files, dialogs, fonts and images outside a browser |
| `packages/web` | Measures text for an app in a page |
| `packages/cli` | `ichor`, the command line |
| `examples/hello` | An app with commands, a plugin, events, a request, a font, an image, and a capability that says no |
| `examples/notes` | An app that keeps its notes in a file, and imports and exports them through the system's dialogs |
| `docs` | The website, made with [Bloody](https://bloodydocs.com/) |

## Status

Version 0.1, on a language before its first stable release. [What has been tested, and where](docs/content/docs/status.md).

## Contributing

[CONTRIBUTING.md](CONTRIBUTING.md) says how to build and test. Report security problems [in private](SECURITY.md).

## License

[MIT](LICENSE-MIT) or [Apache-2.0](LICENSE-APACHE-2.0), at your option. [NOTICE.md](NOTICE.md) names the projects Ichor builds on.
