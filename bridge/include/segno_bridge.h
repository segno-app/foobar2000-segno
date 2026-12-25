#ifndef SEGNO_BRIDGE_H
#define SEGNO_BRIDGE_H

/*
 * segno_bridge.dll: Segno Core for foobar2000, which is its player. A bare "§" is a section of Segno's API, "REQ" a
 * requirement of the Segno desktop apps, "FB" one of this component.
 *
 * Order
 *   segno_open, once                     -> requests can be made
 *   request "signIn", or a kept sign-in  -> segno_start
 *   updates, presses, requests, songs
 *   request "signOut"                    -> segno_start can come again
 *   segno_close
 *
 * Threads
 *   Every function may be called on any thread, at the same time as any other, and also inside a callback, except where
 *   it says otherwise. None waits for the network but segno_close and the segno_stream_ functions.
 *   Updates come one at a time and in order on one thread, answers one at a time on a second, and commands for the
 *   player one at a time and in order on a third. A callback must return soon, must not wait for a thread that calls
 *   segno_close, and must not throw.
 *
 * Memory
 *   Every text is UTF-8, and one that goes in is only read during the call. What a callback is given is valid until it
 *   returns. A stream is freed by segno_stream_close. The bridge itself is never freed: after segno_close every function
 *   can still be called with it and does nothing, so a late call from another thread is harmless.
 *
 * JSON
 *   Times are milliseconds since 1970, durations and places milliseconds, colours 0xRRGGBB. An "index" counts from 0.
 *   What comes out: a member that Segno has nothing for is null. New members can come, and new values: ignore them.
 *   What goes in: a member that is missing, wrong or not described here makes the function return false, and a line in
 *   the log says so. Only a member that is called optional or can be null may be left out. The one exception is
 *   segno_start, which ignores members that it does not know, so that a sign-in kept by another version still works.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct segno_bridge segno_bridge;
typedef struct segno_stream segno_stream;

typedef enum segno_status {
    segno_ok = 0,
    segno_cancelled = 1, /* by segno_cancel, a sign-out or segno_close, or nobody is signed in */
    segno_no_answer = 2, /* Segno did not answer, or is not ready */
    segno_gone = 3,      /* not in the library any more */
    segno_failed = 4,    /* Segno refused, or answered something else */
    /* Only of "signIn", beside no_answer and failed. The first two belong to the address, as no_answer does; the third to
       name and password; the last to none: Segno takes no sign-in for some minutes. */
    segno_bad_address = 5,
    segno_not_segno = 6,
    segno_wrong_credentials = 7,
    segno_too_many_attempts = 8
} segno_status;

typedef struct segno_callbacks {
    void* context; /* given to each callback */

    /*
     * What changed. "type" says which:
     *
     * "connection"
     *     state: "connecting", "online", "reconnecting",
     *            "noAnswer" or "serverError": never online since the start, so offer Try Again,
     *            "signedOut": Segno refused the token, so delete it, request "signOut" and show the sign-in page
     * "live": the live queue, whole each time. Places are those of this moment; while "running" they move on.
     *     queue: null or { id, name, items: [song id], albumIds: [album id or null], blocks: [{ start, count }],
     *            currentIndex, state: "playing" | "paused" | "stopped", finished, shuffle,
     *            repeat: "off" | "all" | "one", station (a DJ's id), playlistId,
     *            now: null or { songId, title, artistName, artistId, albumId, albumName, year, cover, durationMs,
     *                 albumRating } }
     *     holder: the device that plays, { id, name }
     *     playOn: the choices of Play On in their order, [{ id, name, appName, kind, isHolder }]
     *     movingTo: the id of the device that the music is on its way to
     *     lost: the other device that Segno lost while it played, { deviceId, deviceName, kind }
     *     nextStation: the DJ that goes on after the last song, { id, name }
     *     place: { ms, running, durationMs }
     *     here: what this computer plays, a moment ahead of the queue:
     *           { index, songId, playing, ms, running, durationMs, gainDb, gainOf: "album" | "song" | "none" }
     *     nowPlayingAlbumId, canGoNext, canGoBack (Previous and seek)
     * "songs"
     *     songs: [song] of the live queue
     *     missing: [id] of those gone from the library. A song in neither comes later.
     * "queues"
     *     queues: the earlier ones, the last one played first:
     *             [{ id, title, songCount, playedAt, playedBy, finished,
     *                albums: [{ title, artistName, cover, songCount }],
     *                resume (the album it goes on in), done (its songs before that),
     *                shownFrom, shownTo (the albums a row of the menu shows, shownTo not included) }]
     * "colour"
     *     palette, cover: the colour of the window from now on
     * "rated"
     *     albumId, rating: the stars of an album, on whatever page it is
     * "readPageAgain": something in the library changed. Request what the visible page shows once more.
     * "notice": one line for the user
     *     notice: "didNotRespond" (about: device), "couldNot" (about: device, reason: Segno's name for it), "noAnswer",
     *             "refused" (reason: "emptyQueue", "endOfQueue", "nothingToPlay", "noPlayer", "deviceOffline",
     *             "singleRelease", "notFound", "queueChanged", "notReady", "other"), "queueChanged", "nothingToPlay",
     *             "didNotStart", "brokeOff", "unplayable", "noOutput", "skipped" (about: title),
     *             "disliked" (about: album id), "notRated", "internal"
     */
    void (*update)(void* context, const char* json);

    /*
     * What foobar2000 has to play. "do" says what:
     *
     * "load"     current, next (or null), ms, fadesIn: plays current from ms in place of everything before, then next
     *            without a gap
     * "next"     next (or null): replaces the song after the current one. Answered with segno_next_is.
     * "seek"     ms
     * "stop"     silent at once
     * "fadeOut"  the same within 150 ms. The player counts as empty from now on.
     *
     * A song is { start, songId, isFlac, gainDb }. "start" is the number of this one start: never the same again while
     * the program runs. gainDb holds from the first sample to the last, in place of foobar2000's own ReplayGain.
     *
     * "stop" and "fadeOut" are about Segno's songs only. When a file of the user's own plays, it plays on (FB-PLY-04).
     */
    void (*player)(void* context, const char* json);

    /*
     * The answer to a request, exactly one for each that segno_request took. Only segno_close can leave some out, when its
     * time is over. json is null without segno_ok. bytes is null except for "cover".
     */
    void (*answer)(void* context, uint64_t number, int32_t status, const char* json, const uint8_t* bytes, size_t count);
} segno_callbacks;

/*
 * config: { installId (made once, then kept), name (the computer's), model (optional), laptop (optional), version (the
 * component's), folder (for the core's files, the covers and segno.log) }.
 * Null when the config is wrong, a callback is null or the bridge cannot work.
 */
segno_bridge* segno_open(const char* config, const segno_callbacks* callbacks);

/*
 * The end (FB-Q-03): cancels what waits for an answer, gives the music back to Segno and waits for both, longest_ms at
 * most. 1900 lets Segno have the last place in the song and keeps the 2 s. Not inside a callback.
 * After it no callback begins. An answer that was not given by then does not come any more.
 * True: no callback is still running either, so context may be freed. False: one is, so context must stay. A later call
 * waits again and says whether it is over.
 */
bool segno_close(segno_bridge* bridge, uint32_t longest_ms);

/*
 * Starts the core with what "signIn" gave: { address, token, serverId, userId, deviceId }. True: updates come from now
 * on, also when Segno cannot be reached. False: it runs already, or the address is none.
 */
bool segno_start(segno_bridge* bridge, const char* sign_in);

/*
 * Asks for something. The answer comes with this number, which is free again then. It can come before this returns.
 * False: the number is in use, the JSON is wrong or the bridge is closed. Then no answer comes.
 *
 * Below each request is its answer.
 *
 * { "ask": "signIn", address, user, password }
 *     { address, token, serverId, serverName, userId, userName, deviceId }. The token belongs into Windows' protected
 *     storage (FB-SES-04). The password is kept nowhere.
 * { "ask": "signOut" }
 *     { revoked }. Ends the core, then revokes the token. False: it may still be valid at Segno. It cannot be cancelled;
 *     only segno_close ends it early. Wait for the answer before the next segno_start.
 * { "ask": "revoke", address, token }
 *     { revoked }: the same for a "signIn" that nobody waits for any more and that was never started. Neither can this be
 *     cancelled, and it leaves whoever is signed in alone.
 *
 * { "ask": "albumsStart", order }
 *     { albums, headings, total }: the first 120, to show until the whole list is there.
 *     order: "added", "released", "bestNew", "played", "title".
 *     headings: [{ start (index of its first album), kind, ... }] with kind "letter" (letter), "year" (year or null),
 *     "today", "yesterday", "thisWeek", "earlierInMonth" (month 1 to 12), "month" (month), "unknownDate", in Windows'
 *     time zone
 * { "ask": "albums", order }
 *     the same, all
 * { "ask": "firstAlbums", order, count }
 *     the same for a shelf, total null
 * { "ask": "artistsStart" }, { "ask": "artists" }
 *     { artists, total }
 * { "ask": "recentArtists", count }
 *     { artists, total: null }: those of the albums started last
 * { "ask": "playlists" }
 *     [playlist]
 * { "ask": "album", id }
 *     { album, songs }
 * { "ask": "artist", id }
 *     { artist, albums }: the oldest first
 * { "ask": "playlist", id }
 *     { playlist, songs }
 * { "ask": "search", text }
 *     { artists, albums, songs, artistsTotal, albumsTotal, songsTotal, best }: 20 of each kind at most.
 *     best: "artists", "albums", "songs" or null. Enter opens the first of this kind.
 * { "ask": "searchMore", text, kind, offset, count }
 *     the same with more of one kind, 100 at most
 * { "ask": "stations" }
 *     the DJs: [{ id, name, summary, description, icon, albumCount }]
 * { "ask": "undoDislike", stationId, albumId }
 *     {}
 * { "ask": "saveQueue", name, queueId }
 *     the new playlist
 * { "ask": "deletePlaylist", id, version }
 *     { deleted }. False: it is another version by now.
 * { "ask": "server" }
 *     { name, version }, for About
 * { "ask": "cover", cover, pixels, again }
 *     bytes: the picture's file, at least pixels wide if Segno has it so large. From the core's cache when it is there.
 *     again (optional): true when that file is damaged, to get a new one.
 *
 * album
 *     { id, name, artistName, credit: [{ text, artistId }], artists: [{ id, name }], isCompilation,
 *       year (of this release), originalYear, releaseTypes, genres, recordLabel, catalogNumber, editionTitle,
 *       editionYear, media, audioFormat, songCount, durationMs, discs: [{ disc, title, durationMs }], cover, accent,
 *       createdAt, rating (0 to 5), playCount, lastListenedAt,
 *       progress: "playing" | "unfinished" | "finished" | "other",
 *       resume: { songId, index, ms, songDurationMs, at, by },
 *       section (its part of an artist's page): "albums" | "eps" | "singles" | "live" | "compilations" | "soundtracks" |
 *                "remixes" | "demos" | "bootlegs" | "interviews" | "appearsOn" }
 *     In the lists of "albumsStart", "albums" and "firstAlbums" there is no releaseTypes, genres, recordLabel,
 *     catalogNumber, edition, media, audioFormat, discs, playCount or lastListenedAt, and section says nothing.
 * artist
 *     { id, name, sortName, letter, genres, albumCount, releaseCount, songCount, cover, accent, meanRating, playCount,
 *       lastPlayedAt }
 * playlist
 *     { id, name, comment, songCount, durationMs, cover, accent, owner: { id, name }, readOnly, version, updatedAt,
 *       mosaic: [cover] }
 * song
 *     { id, title, albumId, albumName, artistName, albumArtistName, credit, track, disc, discSubtitle, year, durationMs,
 *       cover, suffix (of the file: "flac", "opus", ...) }
 * cover
 *     { id, generated (optional when it goes in) }. The same id is always the same picture.
 * accent, palette
 *     { raw, text, onAccent, backdrop, strength }, see REQ-COL-02
 * by, playedBy
 *     { deviceId, deviceName, kind }. kind: "phone", "tablet", "laptop", "desktop", "car", "web", "other"
 */
bool segno_request(segno_bridge* bridge, uint64_t number, const char* request);

/*
 * True: the answer of this request will be segno_cancelled. False: it has its answer, gets it at this moment, or is a
 * "signOut" or a "revoke". What a request changes at Segno can be done all the same.
 */
bool segno_cancel(segno_bridge* bridge, uint64_t number);

/*
 * What the user does. What comes of it shows in the updates, else a notice says why not.
 * False: nobody is signed in, or the JSON is wrong. Then nothing happens.
 *
 * { "press": "play" }, { "press": "pause" }, { "press": "next" }, { "press": "previous" }
 * { "press": "playHere" }              play on this computer, wherever the music was
 * { "press": "pauseHere" }             pause only what plays or starts here
 * { "press": "seek", ms }
 * { "press": "jump", index, songId }   the song at that index
 * { "press": "transfer", deviceId }    Play On
 * { "press": "shuffle", on }
 * { "press": "repeat", mode }          "off", "all", "one"
 * { "press": "load", what, index, ms }
 *     what: { "album": id }, { "playlist": id }, { "station": id }, { "songs": { ids, name (optional) } } or
 *           { "artist": { id, order: "discography" | "newest" | "best", shuffle (optional, else false) } }
 *     index: the song to start with, always given. A station and an artist begin where Segno says: 0.
 *     ms (optional): the place in that song, else its beginning
 * { "press": "new" }                   an empty queue
 * { "press": "switch", queueId }       goes on with an earlier queue
 * { "press": "skipAlbum" }, { "press": "dislike", albumId (optional, else the one that plays) }    while a DJ plays
 *
 * Edits. The indices are those of the last "live"; songIds, before and after say which songs were meant, so that nothing
 * else is touched when the list changed meanwhile.
 * { "press": "append", songs }         songs: { "ids": [id] } or { "artist": as above }
 * { "press": "playNext", songs }
 * { "press": "insert", songs, at, before, after }
 *     into the gap before index at. before and after: the song ids beside it, null where there is none
 * { "press": "remove", indices, songIds }
 * { "press": "move", indices, songIds, to }
 *     as one block, so that its first song has index to afterwards
 *
 * { "press": "rate", albumId, rating, was }
 *     0 to 5, 0 for none. was: what the user saw
 * { "press": "showing", page }
 *     the page in front, for the colour: "playing" (it has none of its own), "loading" or
 *     { "own": { cover, palette: its accent } }, each of them null if it has none
 * { "press": "tryAgain" }              when Segno could not be reached
 * { "press": "woke" }                  the network came back, or the computer woke
 */
bool segno_press(segno_bridge* bridge, const char* press);

typedef enum segno_player_event_kind {
    segno_sounding = 0,   /* start: it can be heard now */
    segno_place = 1,      /* start, value: ms. About once a second, and after a seek. Without it for 5 s the core takes the
                             output for broken and pauses */
    segno_waiting = 2,    /* start: no bytes have come, so it stands still. Told until it goes on */
    segno_next_is = 3,    /* start: what follows the current song, 0 for nothing */
    segno_advanced = 4,   /* start: the song that was heard to its end, value: the start that is heard now */
    segno_ended = 5,      /* start: it ran to its end, and nothing follows */
    segno_unplayable = 6, /* start, value: ms. This and the next two: it stopped there, and the player is empty */
    segno_broken = 7,     /* the song's bytes broke off */
    segno_no_output = 8   /* no working output, or foobar2000 plays a file of the user's own that does not give way
                             (FB-PLY-04). The core answers both with "stop" and the notice "noOutput". In the second case
                             the component leaves the user's file alone and does not show that notice */
} segno_player_event_kind;

/* What foobar2000's playback does. False: not a start of this session. */
bool segno_player_event(segno_bridge* bridge, int32_t kind, uint64_t start, uint64_t value);

/*
 * The bytes of a song that a command named, as Segno has the file. A song can be opened more than once. Null when it is
 * none of the last 16. All starts of the song that plays can be opened as long as it does, however often it was paused.
 * One thread at a time, but segno_stream_cancel comes from any, and segno_stream_close comes last. Size, read and seek
 * may wait for the network: not in a callback. After segno_close, or a sign-out, a stream that waits is broken; it still
 * has to be closed.
 */
segno_stream* segno_stream_open(segno_bridge* bridge, uint64_t start);
/* -1: unknown, or broken */
int64_t segno_stream_size(segno_stream* stream);
/* How many bytes came, 0 at the end, -1 when it is broken or cancelled. */
int64_t segno_stream_read(segno_stream* stream, uint8_t* buffer, size_t bytes);
bool segno_stream_seek(segno_stream* stream, uint64_t to);
/* Ends a read that waits. Later reads can still give what had come before, also the end. Then they give -1. */
void segno_stream_cancel(segno_stream* stream);
void segno_stream_close(segno_stream* stream);

#ifdef __cplusplus
}
#endif

#endif
