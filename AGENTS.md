# Segno for foobar2000: instructions for agents

`CLAUDE.md` points here. The rules apply equally to people and agents.

If a gitignored `AGENTS.local.md` exists in this checkout, read it too (local machine and test-server overrides).

## Start here

- `README.md` (architecture and build) and `docs/requirements.md` (`FB-…` requirements).
- Shared look and wording:
  [Segno desktop design guide (`segno-client-v0.4.0`)](https://github.com/segno-app/segno-desktop/blob/segno-client-v0.4.0/docs/design-guide.md).
- Wire contract (via `segno-client`):
  [Segno `api-v1.md` (`v0.43.0`)](https://github.com/segno-app/segno/blob/v0.43.0/docs/api/api-v1.md).

## Rules

- **Proportionality & scope.** Hobby project: build the smallest clean thing that meets `docs/requirements.md`. Ask the
  maintainer for unrequested behaviour or missing core capabilities.
- **Segno Core is the only path to Segno.** The component never sends its own HTTP/WS requests, keeps no queue of its
  own, and computes no ReplayGain — missing capabilities are requested in `segno-client`.
- **foobar2000 services first** for playback, settings, menus and shortcuts; hand-made infrastructure needs a one-line
  reason (drawn pages exception: FB-UI-01).
- **Single home for paints & layout measures:** `look/colours` (`look/cover_colours` fallback when the server omits
  `windowColors`) and `look/measures.h`. No page mixes colours directly.
- **Isolation & safety:** test only against a throwaway Segno server and a **portable** copy of foobar2000 (never your
  daily listener). Automated tests stay silent (null output).
- **Privacy, secrets & assets:** never print, log or commit device tokens, passwords, private hosts/paths/people or
  non-shareable real covers (use synthetic/QA covers and placeholder URLs like `https://music.example:7440`).
- **Dependencies:** fetch SDKs/libraries via script at pinned version + checksum; document new ones with a one-line
  reason and compatible licence in `NOTICE`.
- **Docs:** product docs only; describe current behaviour in a neutral voice, update owning docs in the same commit,
  link cross-repo docs by release tag (never `main`), and cite `FB`/`REQ`/`§` ids where helpful.

## Verification & Completion

1. Build warning-free and pass all checks after the final edit:
   - Component: `scripts/check.ps1` (if run without a display, report skipped display-dependent checks explicitly — **a
     skipped check is not a pass**).
   - Bridge (`bridge/`): `cargo fmt --check`, `cargo clippy --all-targets --locked -- -D warnings`, `cargo test --locked`.
   - `bridge/written.json`: **never update blindly to match test output** — verify the generated diff against the
     intended contract change first, then run the component tests.
2. Add red-first regression tests for reproducible bugs and state-transition fixes.
3. Visually inspect every changed page in portable foobar2000 (`scripts/drive.ps1` with `-Test moving` and `-Test still`).
4. Report revision tested, commands/results, any skipped checks, and remaining risks. Stage only intended changes; commit
   message states user-visible impact and requirement ids. High-risk changes and releases require independent review;
   tags/releases require maintainer approval. Security issues follow `SECURITY.md`.
