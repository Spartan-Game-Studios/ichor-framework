# Contributing

Issues and pull requests are welcome. For a large change, open an issue first, so that nobody builds something that does not fit.

## Build and test

```sh
./check.sh
```

That runs every check your computer can: the tests, the networking code, the docs, and a build of the example for each platform. It works on macOS and Linux, opens no window, and names what it skipped because a tool is missing. Logs are in `target/checks`. It does not start the phone apps, so try those yourself after a change that touches them.

The steps you need most, one at a time:

```sh
blood check .
blood test
blood build ichor.cli.main -o target/ichor-cli
cd examples/hello && ../../target/ichor-cli dev
```

For the phones, from `examples/hello`: `../../target/ichor-cli build ios-sim` and `../../target/ichor-cli build android`.
For a page: `../../target/ichor-cli build web`, then `python3 -m http.server -d target/ichor/web`.

After a change in `packages/native/host`, run its check. On a Mac:

```sh
cd packages/native/check
python3 server.py &
clang -std=c23 -fobjc-arc ../host/apple.m -x c check.c -framework Foundation -o /tmp/check && /tmp/check
```

To try `ichor new` with your own changes, commit them, tag the commit `v0.1.0` in a scratch clone, and set `ICHOR_SOURCE` to its path.

## The docs

With [Bloody](https://bloodydocs.com/) 0.3.2 or later:

```sh
cd docs
bloody dev
bloody check --strict
```

`./check.sh` checks the docs too when `bloody` is on your `PATH`, or when `BLOODY` says where it is.

## What a change needs

- A test for what it changes. A platform fix also needs a word on which device or emulator you ran it.
- The docs, when it changes what people see. [The status page](docs/content/docs/status.md) lists only what somebody has run.
- `examples/hello/config.gen.blood` in step with its `ichor.json`: `ichor sync` writes it.

Contributions are licensed under MIT or Apache-2.0, like the rest of the project.
