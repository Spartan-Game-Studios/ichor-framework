# Contributing

Issues and pull requests are welcome. For a large change, open an issue first, so that nobody builds something that does not fit.

## Build and test

```sh
blood check .
blood test
blood build ichor.cli.main -o target/ichor-cli
cd examples/hello && ../../target/ichor-cli dev
```

For the phones, from `examples/hello`: `../../target/ichor-cli build ios-sim` and `../../target/ichor-cli build android`.

To try `ichor new` with your own changes, commit them, tag the commit `v0.1.0` in a scratch clone, and set `ICHOR_SOURCE` to its path.

## The docs

With [Bloody](https://bloodydocs.com/) 0.3.2 or later:

```sh
cd docs
bloody dev
bloody check --strict
```

## What a change needs

- A test for what it changes. A platform fix also needs a word on which device or emulator you ran it.
- The docs, when it changes what people see. [The status page](docs/content/docs/status.md) lists only what somebody has run.
- `examples/hello/config.gen.blood` in step with its `ichor.json`: `ichor sync` writes it.

Contributions are licensed under MIT or Apache-2.0, like the rest of the project.
