# Segno for foobar2000

A component that makes [foobar2000](https://www.foobar2000.org) for Windows a player for
[Segno](https://github.com/segno-app/segno), a self-hosted music server. You browse the albums, artists and playlists on your
server in a window that the component draws itself, foobar2000 plays the music, and the live queue is shared with every
other device that is signed in.

**It is at the beginning: there is nothing to install yet.**

## How it fits together

| Part | What it does |
|---|---|
| [Segno Core](https://github.com/segno-app/segno-desktop) (`segno-client`, Rust) | Everything about Segno: sign-in, library, covers, live queue, who plays. The Segno desktop apps use the same one |
| foobar2000 | Decodes and plays the songs |
| [Columns UI](https://github.com/reupen/columns_ui) | Gives the component its place in foobar2000's window |
| This component, `foo_segno` (C++) | Draws the pages with Direct2D and connects the three |
| `bridge/` (Rust) | Segno Core as a DLL with a C interface, `bridge/include/segno_bridge.h`. It ships beside the component |

## Documents

| Document | What it holds |
|---|---|
| [docs/requirements.md](docs/requirements.md) | What the component must do, numbered and testable |
| [AGENTS.md](AGENTS.md) | The rules for work on this repository, for people and agents |
| [SECURITY.md](SECURITY.md) | How to report a security problem |
| [Design guide](https://github.com/segno-app/segno-desktop/blob/main/docs/design-guide.md) of the Segno desktop apps | The look and words. The requirements say which parts apply here |
| [Segno's API](https://github.com/segno-app/segno/blob/v0.42.0/docs/api/api-v1.md) | What the server does |

## Building

The bridge needs [rustup](https://rustup.rs), which picks the version in `bridge/rust-toolchain.toml`, and Visual Studio 2022
or its Build Tools with C++. In `bridge/`:

```powershell
cargo build --release --locked
```

The results are `target/release/segno_bridge.dll` and its import library `segno_bridge.dll.lib`. The first build fetches the
crates and Segno Core.

## Taking part

Issues and pull requests are welcome. [AGENTS.md](AGENTS.md) says when a change is ready.

## Licence

Copyright 2026 The Segno Authors, under the [Apache License 2.0](LICENSE).

foobar2000 is a program by Peter Pawlowski. This project is not connected with it and does not distribute it.
