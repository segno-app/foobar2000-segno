# Segno for foobar2000

A component that makes [foobar2000](https://www.foobar2000.org) for Windows a player for
[Segno](https://github.com/segno-app/segno), a self-hosted music server. You browse the albums, artists and playlists on your
server in a window that the component draws itself, foobar2000 plays the music, and the live queue is shared with every
other device that is signed in.

**It is at the beginning.** It plays, shows and searches the library, edits the live queue, moves the music to another device, and
has Segno's DJs. It gives screen readers names and states, but has not been tried with one yet, and there is no release: build it
yourself.

## How it fits together

| Part | What it does |
|---|---|
| [Segno Core](https://github.com/segno-app/segno-desktop) (`segno-client`, Rust) | Everything about Segno: sign-in, library, covers, live queue, who plays. The Segno desktop apps use the same one |
| foobar2000 | Decodes and plays the songs |
| [Columns UI](https://github.com/reupen/columns_ui) | Gives the component its place in foobar2000's window |
| This component, `foo_segno` (C++) | Draws the pages with Direct2D and connects the three |
| `bridge/` (Rust) | Segno Core as a DLL with a C interface, `bridge/include/segno_bridge.h`. It must lie beside the component |

## Documents

| Document | What it holds |
|---|---|
| [docs/requirements.md](docs/requirements.md) | What the component must do, numbered and testable |
| [AGENTS.md](AGENTS.md) | The rules for work on this repository, for people and agents |
| [SECURITY.md](SECURITY.md) | How to report a security problem |
| [Design guide](https://github.com/segno-app/segno-desktop/blob/main/docs/design-guide.md) of the Segno desktop apps | The look and words. The requirements say which parts apply here |
| [Segno's API](https://github.com/segno-app/segno/blob/v0.42.0/docs/api/api-v1.md) | What the server does |

## Building

It needs Visual Studio 2022 or its Build Tools with C++, and [rustup](https://rustup.rs) for the bridge. The first build also
fetches the Rust crates and Segno Core.

```powershell
scripts\fetch-deps.ps1   # once: the SDKs, at a fixed version and checksum
scripts\build.ps1        # everything, and the package out\foo_segno.fb2k-component
scripts\check.ps1        # builds it as Release and Debug and runs the tests
```

foobar2000 installs the package from its preferences, under Components. Then choose the panel "Segno" in Columns UI's layout.

Pass on only what `build.ps1` makes: a DLL from a plain `cargo build` names the folders it was built in. Two builds in one folder
at the same time break each other.

`scripts\drive.ps1` shows the panel with made-up music, without foobar2000 and without a server. It can also steer the component
in a portable foobar2000 and take pictures.

| Project in `foo_segno/` | What it holds |
|---|---|
| `foo_segno_ui` | A static library with everything that is drawn. It knows nothing of foobar2000 |
| `foo_segno` | The component itself: the panel, foobar2000 as the player, and the service that connects both with the bridge |
| `foo_segno_tests` | The unit tests, and the panel with made-up music |

## Taking part

Issues and pull requests are welcome. [AGENTS.md](AGENTS.md) says when a change is ready.

## Licence

Copyright 2026 The Segno Authors, under the [Apache License 2.0](LICENSE).

foobar2000 is a program by Peter Pawlowski. This project is not connected with it and does not distribute it.
