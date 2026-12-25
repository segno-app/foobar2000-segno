# Setup

`foobar2000-segno.iss` is the setup program, and names the versions of foobar2000 and Columns UI that it fetches. Raise a version
together with its checksum, then try a new install and an update.

| File | What it is |
|---|---|
| `segno.fcl` | Columns UI's layout with the Segno panel alone in it, exported by Columns UI |
| `profile/configuration/foo_ui_columns.dll.cfg` | Columns UI's settings after that layout was imported |
| `profile/config.sqlite` | foobar2000's settings with two entries only: Columns UI is the window, and both windows are known, so the first start asks nothing |

A profile that somebody has used never goes in here: it names devices of their network.
