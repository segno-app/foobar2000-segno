# Segno for foobar2000: requirements

What the component must do, as testable requirements. It is a client of Segno like the
[Segno desktop apps](https://github.com/segno-app/segno-desktop), built on the same core.

Assumed everywhere: one user, a few devices, up to about 3,000 albums and 30,000 songs, a home network, foobar2000 2.x for
Windows (x64) with Columns UI.

**Check** says how a requirement is proven: **T** an automated test, **S** a run against a test server with a second device,
**V** a look at the running component or its pictures, **H** somebody tries it by hand or by ear.

## 1. What applies from the desktop apps

The [desktop requirements](https://github.com/segno-app/segno-desktop/blob/segno-client-v0.4.0/docs/requirements.md) apply here too, and are not
repeated. "The app" there is this component. Rows for **C** are met by Segno Core, but where they speak of sound,
the component's player has to do its part.

| Desktop requirements | Here |
|---|---|
| REQ-P (principles) | All but REQ-P-01: see FB-UI-01 |
| REQ-SES, REQ-SEC (sign-in, connection, secrets) | All, with section 2 |
| REQ-CON, REQ-PLY (live queue, playing here) | All |
| REQ-SND (sound) | All but REQ-SND-05, -06 and -09: output and volume are foobar2000's. Segno's ReplayGain takes the place of foobar2000's own for Segno's songs |
| REQ-COL (album colour) | All but REQ-COL-01, -02 and -09, and a page does not keep the old colour of REQ-COL-05: see FB-UI-02 and FB-UI-03 |
| REQ-BRW, REQ-QUE (pages, queue, player bar, Now Playing) | All, with FB-UI-10 for the rating in Now Playing. What stands in a title bar there stands in a bar at the top of the panel |
| REQ-SPD, REQ-QLT for **A** | All |
| REQ-DSK, REQ-MOV | None: section 3 has what takes their place |

The [design guide](https://github.com/segno-app/segno-desktop/blob/segno-client-v0.4.0/docs/design-guide.md) decides look and words. Where it differs by
system, Windows applies. Its rule "native first" and what it says about the window itself do not: FB-UI-01.

## 2. Sign-in

| Id | Requirement | Check |
|---|---|---|
| FB-SES-01 | Without a sign-in the panel shows the sign-in page. Nothing has to be found in a menu or in the preferences first. | V |
| FB-SES-02 | What goes wrong is said on that page, at the field it belongs to. What was typed stays, except the password. | T, V |
| FB-SES-03 | The text fields are Windows' own, so input methods, password managers and screen readers work with them. | V, H |
| FB-SES-04 | The token is kept in Windows' protected storage. It is never in foobar2000's settings, so a copied profile holds no sign-in. | T |
| FB-SES-05 | Sign out in the menu asks first, and Cancel is the default. | T, V |

## 3. The panel

| Id | Requirement | Check |
|---|---|---|
| FB-UI-01 | The component draws its pages itself with Direct2D and DirectWrite, in one Columns UI panel. foobar2000 and Columns UI have no controls for covers, pages and movement in the look of the Segno apps. | V |
| FB-UI-02 | Pages are neutral, so that only the covers have colour. They are dark or light as Windows is for apps, or as chosen in foobar2000's preferences under Advanced, Display, Segno, and change at once. With high contrast on, Windows' own colours apply. | T, V |
| FB-UI-03 | The page of an album and Now Playing take the colours of their cover: one flat ground, an ink and one accent. Until they are known, and without a cover, they are neutral. Words have a contrast of at least 4.5 : 1 on the ground of an album's page and in menus, and of 3 : 1 on highlights and pills. The accent has at least 3 : 1 there and is for signs. Now Playing has the colours of its cover as they are, and the artist and the playing song stand there in the accent. In Now Playing the song's waveform is the seek bar. It is lower in a low window, so that the cover gets the room. A song without a waveform has a plain bar. Between the cover and the waveform stands one row: the times, the buttons, and at its end Play On, the volume, the menu, the DJ and Queues, which open upwards. The bar at the top has only the sign that closes it, and there is no button for the queue, because none is beside it. The title gets smaller until it fits, and a longer one stands on two lines; the list always begins at the same height. The list begins with the entire current group and shows everything after it. An album block is one group, and all consecutive singles and pairs between blocks form one group. Earlier groups remain in Queue and reappear when playback returns to them. A contiguous run of at least three songs of one album has numbered rows from its first song; the current run has no heading, and other runs have a Queue-style album heading. Pairs and singles each have a cover row with artist and album. The playing song keeps its number and has a static playing sign immediately before its title, or the device sign when another device plays. The playing song stands in the player bar on a tile in the colours of its own cover, on every page. While nothing plays there is no tile, no time and no waveform. | T, V |
| FB-UI-04 | The queue is 280 wide at first. Its width changes by dragging its edge, and a double click there sets it back. Width and visibility are remembered, and so are the order of the albums, whether Details is folded, and which albums of an artist come first. | V |
| FB-UI-05 | A right click opens the menu of the music under the pointer, and the button with three lines Segno's own entries and all of foobar2000's menus. These menus are drawn like the panel, with signs, in the colours of what is behind them. Mouse, keyboard and screen reader find in them what they find in Windows' menus, and they can leave the panel. | T, V |
| FB-UI-06 | Every action can be reached by keyboard, outside text fields foobar2000's own shortcuts keep working, except the few keys that the panel's tooltips and menus name, and a screen reader is told names and states. Space plays and pauses, except in a text field, a dialog, a menu or a flyout, and on a button or link that the Tab key has gone to, which it presses. In Now Playing N and P go to the next and the previous song, and the left and right arrow keys 10 seconds back or on, as they do on the waveform, unless the stars or the volume have the keyboard. | V, H |
| FB-UI-07 | Movement leads the eye and holds nobody up. It can be interrupted, and with Windows' animations off everything changes at once. A page grows as a circle from what opened it: the cover, the word, or the place where the menu was opened. Its pieces come when the edge of the circle reaches them, and a cover that both pages show flies to its large place. Back turns this round, also half-way, and leads to where the cover stands then. Now Playing grows from the cover in the player bar in the same way, and each time its waveform rises from left to right. From the click on, mouse and keys are for the page that comes, and at most three are on their way at once. In Now Playing the next song's look spreads as a circle over the last one's, from the middle of the cover or from the row that was clicked, and the waveform goes over from left to right. A new cover swings in from the side that the music goes to; the same cover stands still. While the music is paused the cover is a little smaller, and Play and Pause turn into each other. In the queue and in Now Playing's list a song that stays glides to its new place, a new one fades in, and one that is gone fades out. Under the pointer one plate for each list glides from row to row, and fades out where there is none; in a list it goes out while the keyboard chooses, in a menu the keys move it too. In the row under the pointer ▶, or Pause for the song that plays, stands at once: in the place of the number, on the whole of a small cover, which gets darker, or in its disc on a cover with marks. On a tile it comes after a moment. The large cover in Now Playing and on the page of an album, artist or playlist leans away from the pointer over it, at most 6.5 degrees, and swings back; it comes upright when it flies, and stands flat while music is dragged and while a menu is open. The last look stays until the next cover's colours are there, at most 1.5 seconds. | T, V |
| FB-UI-08 | It works at 100 to 200 % scaling, on several screens with different scaling, and from 900 × 608 logical pixels, which is what the smallest window leaves. From 900 on the queue stands beside the page: the page keeps at least 640, the queue has what is left, from 260 to its usual or chosen width, and nothing is cut off or covered. In a narrower panel, beside other panels, the queue lies over the page. | T, V |
| FB-UI-09 | A page or part knows nothing of the panel that hosts it, so that a part can also become a panel of its own. | T |
| FB-UI-10 | Now Playing and the menu of the playing song offer a rating only while an album plays: the song is in an album block of the queue (REQ-QUE-02). For a song that stands alone in the queue they show no stars. | T, V |
| FB-UI-11 | While the panel alone fills Columns UI's layout, foobar2000's window gets no smaller than leaves the panel 900 × 608 logical pixels. With the caption that is 900 × 640, the smallest window of Segno's Windows app. A window that was left smaller grows once, unless it is snapped to a side, maximised or minimised. Beside other panels, in splitters or tabs, there is no limit. | T, S |
| FB-UI-12 | An artist's page shows the albums as REQ-BRW-05 has them. The picture with the facts below it, the name and the buttons stay, and only the albums scroll, with the wheel and the keys from everywhere on the page. The page is neutral, because it shows many covers. The setting for one list by year stands in foobar2000's preferences under Advanced, Display, Segno, and applies at once. | T, V |
| FB-UI-13 | Artists has first the artists played last, as circles of one size whose gaps fill the width, and below them all artists with their number and a "Filter artists" field, as rows under their letters in up to three columns: the picture, the name and the number of albums. While filtering, Recently played hides and matching ignores case and accents. The number of all of them, and "No results" when nothing matches, come with the whole list and not while only its beginning is there. A click anywhere on a row opens the artist. | T, V |

Columns UI has no smallest window and asks no panel for one: splitters only divide their own room by such limits, and would push other
panels out of sight. FB-UI-11 therefore stands in the messages of foobar2000's window (`SetWindowSubclass`) and only ever raises the
smallest size in Windows' question for it, `WM_GETMINMAXINFO`.

## 4. foobar2000

| Id | Requirement | Check |
|---|---|---|
| FB-PLY-01 | foobar2000 plays Segno's songs with its own output, volume and signal processing. When that output cannot be opened or goes away, the live queue is paused at its place, and a notice says why. | T, S, H |
| FB-PLY-02 | foobar2000's Play, Pause, Stop, Next, Previous and seek commands and the media keys control the live queue while music from Segno plays here. | S, H |
| FB-PLY-03 | When the user starts a file of their own, it plays, and the live queue is paused at its place. It is never changed by that. | T, S |
| FB-PLY-04 | A file of the user's own gives way to a start on this computer and to Play On from another device. It does not give way when Play is pressed on another device: that start fails there. | T, S |
| FB-PLY-05 | The user's own playlists are never changed. Segno's songs stand in a playlist of the component, "Segno", which nobody can edit and which is gone when foobar2000 closes. | T, S |
| FB-PLY-06 | What the user has put into foobar2000's own playback queue stays there, and plays after the live queue's last song. foobar2000 itself empties it when the user starts a file by hand. | T, S |

## 5. Speed and quality

| Id | Requirement | Check |
|---|---|---|
| FB-Q-01 | While nothing moves nothing is drawn, and a hidden panel draws and loads nothing. | T |
| FB-Q-02 | While 3,000 albums scroll, a frame takes less than 16 ms on integrated graphics at 1920 × 1080. | S |
| FB-Q-03 | foobar2000 closes within 2 s, also when Segno does not answer. | T, S |

## 6. What Segno Core lacks

- It has bindings for C# and Swift only. The component brings a small one of its own for C++.
