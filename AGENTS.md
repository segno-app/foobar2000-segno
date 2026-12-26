# Segno for foobar2000: instructions for agents

`CLAUDE.md` points here. The rules are the same for people.

If there is an `AGENTS.local.md`, read it as well: it holds what applies to your machine and test server only. Git ignores
it, so a new clone and a new worktree do not have it yet: put it there before you start.

## Start here

1. `README.md` says what this is and what it is made of.
2. `docs/requirements.md` says what the component must do.
3. The [design guide](https://github.com/segno-app/segno-desktop/blob/segno-client-v0.4.0/docs/design-guide.md) of the Segno desktop apps
   says how it looks and which words it uses. The requirements say which parts of it apply.

## Rules

- **Proportionality.** A hobby project for a few users. Build the smallest thing that meets the requirement.
- **Requirements first.** Work names the requirement it meets. Behaviour that no requirement covers is a question for the
  maintainer.
- **Segno Core is the only way to Segno.** The component sends no request of its own and never works around a gap: what
  the core lacks is asked for there.
- **Segno owns the state and the derived data.** The component shows Segno's live state, sends commands, and plays only with
  a lease Segno granted. It keeps no queue of its own and works out no loudness value.
- **foobar2000's own services first** for playback, settings, menus and shortcuts. Hand-made infrastructure needs a one-line
  reason in the code. The drawn pages are the exception, with their reason in FB-UI-01.
- **Colour has one place.** `look/colours` has every paint, for neutral pages and for a cover's colours, and `look/cover_colours` works
  those out from the cover when Segno does not serve `windowColors`. No page mixes a colour. The frame's measures have one place too, `look/measures.h`.
- **Test servers.** Test against a Segno of your own that holds nothing you would miss, never against one in daily use.
- **A foobar2000 of its own.** Try the component in a portable copy of foobar2000, never in the one you listen with.
- **Silent tests.** Automated tests play to a null output.
- **Secrets.** Never print, log or commit a device token or password.
- **Private things stay out:** no names of your hosts, servers, accounts, folders or people in code, scripts, tests,
  pictures, documents or commit messages. Examples use made-up names such as `https://music.example:7440`.
- **Pictures** show only covers that are free to share, such as made-up ones.
- **Nothing foreign is copied in.** SDKs and libraries are fetched by a script at a fixed version and checksum. A new one needs
  a one-line reason and a licence that allows it, and `NOTICE` names what ends up in the component.

## Documents

- They say how things work now, in a neutral voice: no dates, no history, no names, no "amended" or "superseded". Rewrite a
  section in place and delete what it replaces. History lives in git.
- Only product documents live here. Reviews, plans, proposals and decision logs do not.
- One owner for each fact, no copies. Another project's document is linked at the version tag we build against, never to `main`.
- A doc over about 60 KB is trimmed or split before more is added; normative reference specs are exempt so they stay searchable in one place.
- A change of behaviour changes its document in the same commit. Removing a feature removes its documents, scripts and
  settings too.
- Comments and test names cite requirements (FB, or REQ for those of the desktop apps) and sections of Segno's API (§), never reviews, dates or people.

## When a change is ready

1. It builds without warnings, and its tests pass. A fixed fault has a test that failed before, where one is possible.
   The component: `scripts/check.ps1` ends with "all checks passed", with a screen connected, or it leaves some checks out and
   says so. In `bridge/`: `cargo fmt --check`, `cargo clippy --all-targets --locked -- -D warnings` and `cargo test --locked`.
   `bridge/written.json` is what the bridge writes. When its test fails after a wanted change, put in what the test prints, then
   run the component's tests.
2. You looked at every page you changed, in the running foobar2000. `scripts/drive.ps1` steers a portable copy and takes
   pictures; `-Test moving` and `-Test still` show it with and without animations.
3. The documents say what is true now, in the same commit.
4. Somebody who did not write it has reviewed it, also for history notes, private names and missing document changes.
5. The commit's first line says what is different for the user or the reader, and its text names the requirement.

Questions for the maintainer go into an issue; problems of security never do (`SECURITY.md`).
