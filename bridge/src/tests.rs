//! The C functions against a small Segno on this computer. No sound: foobar2000's part is played by the tests.
#![allow(unsafe_code)]

use std::{
    collections::HashMap,
    ffi::{CStr, CString, c_char, c_void},
    path::PathBuf,
    sync::{Arc, LazyLock, Mutex, mpsc},
    thread,
    time::{Duration, Instant},
};

use futures_util::{SinkExt, StreamExt};
use serde_json::{Value, json};
use tokio::{
    io::{AsyncReadExt, AsyncWriteExt},
    net::{TcpListener, TcpStream},
    runtime::Runtime,
    sync::broadcast,
};
use tokio_tungstenite::tungstenite::Message;

use crate::{
    Bridge, SongStream,
    border::*,
    host::{Given, lock},
    requests::Failure,
};

const TOKEN: &str = "tok-secret";
const PASSWORD: &str = "pass word";
const PATIENCE: Duration = Duration::from_secs(5);

/// What the core asks for in a list of albums.
const FIELDS: &str = "fields=id,name,letter,artistName,credit,artists,isCompilation,year,releaseDate,originalReleaseDate,\
    songCount,durationMs,cover,accent,createdAt,lastStartedAt,userRating,progress,resume";

/// Everything the tests keep on disk. The log of all of them is in it.
static ROOT: LazyLock<PathBuf> = LazyLock::new(|| {
    let root = std::env::temp_dir().join("segno-bridge-tests");
    let _ = std::fs::remove_file(root.join("segno.log"));
    crate::log::start(&root);
    root
});

#[derive(Clone)]
enum Answer {
    Now(String),
    Never,
}

struct State {
    /// By method and path. Without one the answer is 503.
    answers: Mutex<HashMap<String, Answer>>,
    asked: Mutex<Vec<String>>,
    frames: broadcast::Sender<String>,
    /// What a new push channel gets first.
    greeting: Mutex<Vec<String>>,
}

struct Segno {
    address: String,
    state: Arc<State>,
    runtime: Runtime,
}

fn whole(status: &str, headers: &str, body: &str) -> Answer {
    let length = body.len();
    Answer::Now(format!(
        "HTTP/1.1 {status}\r\n{headers}connection: close\r\ncontent-length: {length}\r\n\r\n{body}"
    ))
}

fn frame(id: u64, kind: &str, data: &Value) -> String {
    json!({ "id": id, "type": kind, "serverTime": "2026-12-22T04:00:00.100Z", "data": data }).to_string()
}

fn queue(state: &str, lease: &Value) -> Value {
    json!({ "id": "q_1", "name": "Mine", "items": ["so_1", "so_2", "so_3", "so_4"],
        "albumIds": ["al_1", "al_1", "al_1", "al_2"], "currentIndex": 0, "positionMs": 1500, "positionMsAt": 1500,
        "state": state, "version": 7, "lease": lease,
        "now": { "songId": "so_1", "title": "One", "durationMs": 60000, "albumId": "al_1", "cover": { "id": "cv_1" } } })
}

fn view() -> Value {
    let device = |id: &str, name: &str, kind: &str, online: bool| {
        json!({ "deviceId": id, "deviceName": name, "appName": "Segno", "kind": kind, "online": online,
            "isHolder": false, "canPlay": true })
    };
    json!({ "queue": queue("paused", &Value::Null), "nowPlayingAlbumId": "al_1",
        "devices": [device("d-phone", "Phone", "phone", true), device("d-off", "Old", "car", false),
            device("d-1", "PC", "desktop", true)],
        "endOfQueue": { "stationId": "st_1", "name": "Radio" } })
}
impl Segno {
    fn new() -> Self {
        let runtime =
            tokio::runtime::Builder::new_multi_thread().worker_threads(2).enable_all().build().unwrap();
        let listener = runtime.block_on(TcpListener::bind("127.0.0.1:0")).unwrap();
        let address = listener.local_addr().unwrap().to_string();
        let hello = json!({ "serverId": "s-1", "deviceId": "d-1", "heartbeatMs": 25000, "resumed": false });
        let state = Arc::new(State {
            answers: Mutex::default(),
            asked: Mutex::default(),
            frames: broadcast::channel(64).0,
            greeting: Mutex::new(vec![frame(41, "hello", &hello), frame(42, "live.updated", &view())]),
        });
        let served = state.clone();
        runtime.spawn(async move {
            while let Ok((socket, _)) = listener.accept().await {
                tokio::spawn(serve(socket, served.clone()));
            }
        });
        let segno = Self { address, state, runtime };
        segno.answers("POST auth/login", whole("200 OK", "", &login()));
        segno.answers("POST auth/logout", whole("204 No Content", "", ""));
        segno
    }

    fn answers(&self, what: &str, answer: Answer) {
        lock(&self.state.answers).insert(what.into(), answer);
    }

    fn gives(&self, what: &str, body: &Value) {
        self.answers(what, whole("200 OK", "", &body.to_string()));
    }

    fn says(&self, id: u64, kind: &str, data: &Value) {
        let _ = self.state.frames.send(frame(id, kind, data));
    }

    /// The first request that begins like this, once it is there. It is told only once.
    fn asked(&self, start: &str) -> String {
        let late = Instant::now() + PATIENCE;
        loop {
            let mut asked = lock(&self.state.asked);
            if let Some(place) = asked.iter().position(|request| request.starts_with(start)) {
                return asked.remove(place);
            }
            assert!(Instant::now() < late, "nobody asked for {start}, but for {asked:#?}");
            drop(asked);
            thread::sleep(Duration::from_millis(5));
        }
    }
}

fn login() -> String {
    json!({ "token": TOKEN, "user": { "id": "u_1", "name": "alice" }, "device": { "id": "d-1", "name": "PC" },
        "server": { "id": "s-1", "name": "Living room" } })
    .to_string()
}

async fn serve(mut socket: TcpStream, state: Arc<State>) {
    let mut start = [0; 19];
    while socket.peek(&mut start).await.unwrap_or(0) < start.len() {
        tokio::time::sleep(Duration::from_millis(1)).await;
    }
    if start.starts_with(b"GET /api/v1/events") {
        return push(socket, state).await;
    }
    let mut request = Vec::new();
    let text = loop {
        if socket.read_buf(&mut request).await.unwrap_or(0) == 0 {
            return;
        }
        let text = String::from_utf8_lossy(&request);
        let Some((head, body)) = text.split_once("\r\n\r\n") else { continue };
        let length =
            head.to_lowercase().lines().find_map(|line| line.strip_prefix("content-length: ")?.parse().ok());
        if body.len() >= length.unwrap_or(0) {
            break text.replacen("/api/v1/", "", 1);
        }
    };
    let what = text.split(" HTTP/").next().unwrap_or_default().to_owned();
    lock(&state.asked).push(text);
    let answer = lock(&state.answers).get(&what).cloned();
    match answer.unwrap_or_else(|| whole("503 Service Unavailable", "", "")) {
        Answer::Now(answer) => _ = socket.write_all(answer.as_bytes()).await,
        Answer::Never => std::future::pending().await,
    }
}

async fn push(socket: TcpStream, state: Arc<State>) {
    let Ok(mut socket) = tokio_tungstenite::accept_async(socket).await else { return };
    let mut frames = state.frames.subscribe();
    let greeting = lock(&state.greeting).clone();
    for frame in greeting {
        let _ = socket.send(Message::text(frame)).await;
    }
    loop {
        tokio::select! {
            frame = frames.recv() => match frame {
                Ok(frame) => _ = socket.send(Message::text(frame)).await,
                Err(_) => return,
            },
            message = socket.next() => if !matches!(message, Some(Ok(_))) { return },
        }
    }
}

type Answered = (u64, i32, Value, Option<Vec<u8>>);

/// What the C++ side hears.
struct Heard {
    updates: mpsc::Sender<Value>,
    player: mpsc::Sender<Value>,
    answers: mpsc::Sender<Answered>,
}

fn read(json: *const c_char) -> Value {
    if json.is_null() {
        return Value::Null;
    }
    // SAFETY: a text of the bridge.
    serde_json::from_slice(unsafe { CStr::from_ptr(json) }.to_bytes()).unwrap()
}

fn heard<'a>(context: *mut c_void) -> &'a Heard {
    // SAFETY: from `Component::with`, which never frees it.
    unsafe { &*context.cast::<Heard>() }
}

extern "C" fn on_update(context: *mut c_void, json: *const c_char) {
    let _ = heard(context).updates.send(read(json));
}

extern "C" fn on_player(context: *mut c_void, json: *const c_char) {
    let _ = heard(context).player.send(read(json));
}

extern "C" fn on_answer(
    context: *mut c_void,
    number: u64,
    status: i32,
    json: *const c_char,
    bytes: *const u8,
    count: usize,
) {
    // SAFETY: the bridge gives `count` bytes.
    let bytes = (!bytes.is_null()).then(|| unsafe { std::slice::from_raw_parts(bytes, count) }.to_vec());
    let _ = heard(context).answers.send((number, status, read(json), bytes));
}

/// The C++ side.
struct Component {
    bridge: *mut Bridge,
    folder: PathBuf,
    updates: mpsc::Receiver<Value>,
    player: mpsc::Receiver<Value>,
    answers: mpsc::Receiver<Answered>,
}

fn text(json: &Value) -> CString {
    CString::new(json.to_string()).unwrap()
}

impl Component {
    fn new(name: &str) -> Self {
        Self::with(name, &"install-1".into())
    }

    fn with(name: &str, install_id: &Value) -> Self {
        Self::given(name, install_id, |heard| Given {
            context: Box::into_raw(Box::new(heard)).cast(),
            update: Some(on_update),
            player: Some(on_player),
            answer: Some(on_answer),
        })
    }

    fn given(name: &str, install_id: &Value, callbacks: impl FnOnce(Heard) -> Given) -> Self {
        let folder = ROOT.join(format!("{name}-{}", std::process::id()));
        let config = json!({ "installId": install_id, "name": "PC", "version": "0.1", "folder": folder });
        let ((updates, on_updates), (player, on_commands), (answers, on_answers)) =
            (mpsc::channel(), mpsc::channel(), mpsc::channel());
        let callbacks = callbacks(Heard { updates, player, answers });
        // SAFETY: as the header asks for, here and below.
        let bridge = unsafe { segno_open(text(&config).as_ptr(), &callbacks) };
        assert!(!bridge.is_null());
        Self { bridge, folder, updates: on_updates, player: on_commands, answers: on_answers }
    }
    /// Signed in and online.
    fn online(name: &str, segno: &Segno) -> Self {
        let component = Self::new(name);
        assert!(component.start(segno));
        component.update("live");
        component
    }

    fn start(&self, segno: &Segno) -> bool {
        let sign_in = json!({ "address": segno.address, "token": TOKEN, "serverId": "s-1", "userId": "u_1",
            "deviceId": "d-1" });
        unsafe { segno_start(self.bridge, text(&sign_in).as_ptr()) }
    }

    fn request(&self, number: u64, request: &Value) -> bool {
        unsafe { segno_request(self.bridge, number, text(request).as_ptr()) }
    }

    /// The number of the press, or 0.
    fn press(&self, press: &Value) -> u64 {
        unsafe { segno_press(self.bridge, text(press).as_ptr()) }
    }

    fn event(&self, kind: i32, start: u64, value: u64) -> bool {
        unsafe { segno_player_event(self.bridge, kind, start, value) }
    }

    fn answer(&self) -> Answered {
        self.answers.recv_timeout(PATIENCE).unwrap()
    }

    /// The JSON of an answer without a mistake.
    fn asks(&self, request: &Value) -> Value {
        assert!(self.request(1, request), "{request}");
        let (number, status, json, _) = self.answer();
        assert_eq!((number, status), (1, 0), "{request}");
        json
    }

    fn fails(&self, request: &Value) -> i32 {
        assert!(self.request(1, request), "{request}");
        self.answer().1
    }

    /// The next update of this type.
    fn update(&self, kind: &str) -> Value {
        loop {
            let update = self.updates.recv_timeout(PATIENCE).unwrap();
            if update["type"] == kind {
                return update;
            }
        }
    }

    fn command(&self, what: &str) -> Value {
        let command = self.player.recv_timeout(PATIENCE).unwrap();
        assert_eq!(command["do"], what, "{command}");
        command
    }

    fn close(&self) -> bool {
        unsafe { segno_close(self.bridge, 1_900) }
    }
}

impl Drop for Component {
    fn drop(&mut self) {
        self.close();
        let _ = std::fs::remove_dir_all(&self.folder);
    }
}

/// REQ-SES-01, REQ-SES-05, REQ-SEC-02.
#[test]
fn a_sign_in_gives_what_a_start_takes() {
    let segno = Segno::new();
    let component = Component::new("sign-in");
    let sign_in = component
        .asks(&json!({ "ask": "signIn", "address": segno.address, "user": "alice", "password": PASSWORD }));
    let expected = json!({ "address": format!("http://{}", segno.address), "token": TOKEN, "serverId": "s-1",
        "serverName": "Living room", "userId": "u_1", "userName": "alice", "deviceId": "d-1" });
    assert_eq!(sign_in, expected);
    let request = segno.asked("POST auth/login").to_lowercase();
    for part in
        ["platform=windows", "app=foobar2000-segno", "kind=desktop", "player=1", "installid=install-1"]
    {
        assert!(request.contains(part), "{part} in {request}");
    }
    assert!(unsafe { segno_start(component.bridge, text(&sign_in).as_ptr()) });
    assert_eq!(component.update("live")["queue"]["id"], "q_1");
    assert!(!component.start(&segno), "one is running");
    // A mistake in the C++ side must not write a password either.
    assert!(!component.request(2, &json!({ "ask": PASSWORD })));
    component.close();
    let log = std::fs::read_to_string(ROOT.join("segno.log")).unwrap();
    assert!(
        log.contains("JSON that is not in the header") && !log.contains(TOKEN) && !log.contains(PASSWORD)
    );
}

/// FB-SES-02.
#[test]
fn a_sign_in_says_what_is_wrong() {
    let segno = Segno::new();
    let component = Component::new("sign-in-errors");
    let tries = |address: &str| {
        component.fails(&json!({ "ask": "signIn", "address": address, "user": "alice", "password": "x" }))
    };
    let problem = |code: &str| json!({ "code": code }).to_string();
    let cases = [
        (whole("401 No", "", &problem("unauthorized")), Failure::WrongCredentials),
        (whole("429 No", "", &problem("rate_limited")), Failure::TooManyAttempts),
        (whole("404 No", "", "<html>"), Failure::NotSegno),
        (whole("200 OK", "", "<html>"), Failure::NotSegno),
        (whole("503 No", "", ""), Failure::NoAnswer),
        (whole("409 No", "", &problem("version_conflict")), Failure::Failed),
    ];
    for (answer, expected) in cases {
        segno.answers("POST auth/login", answer);
        assert_eq!(tries(&segno.address), expected as i32, "{expected:?}");
    }
    // REQ-SES-09: an older or newer Segno may not know this way of signing in.
    segno.answers("POST auth/login", whole("404 No", "", &problem("not_found")));
    for (version, expected) in [(2, Failure::AppTooOld), (0, Failure::ServerTooOld)] {
        segno.gives("GET health", &json!({ "apiVersions": [version] }));
        assert_eq!(tries(&segno.address), expected as i32, "{expected:?}");
    }
    assert_eq!(tries("ftp://music.example"), Failure::BadAddress as i32);
    let address = segno.address.clone();
    drop(segno.runtime);
    assert_eq!(tries(&address), Failure::NoAnswer as i32, "nobody is there");
}

/// REQ-CON-01, REQ-CON-08, REQ-QUE-02, REQ-COL-01, REQ-QUE-09, REQ-BRW-10.
#[test]
fn updates_say_what_segno_has() {
    let segno = Segno::new();
    let palette = json!({ "raw": "#102030", "text": "#ffffff", "onAccent": "#000000",
        "backdrop": { "color": "#000010", "strength": 1.0 } });
    segno.gives("GET covers/cv_1/accent", &palette);
    let mut songs = queue("paused", &Value::Null);
    let song = json!({ "id": "so_1", "title": "One", "durationMs": 60000, "file": { "suffix": "flac" } });
    songs["songs"] = json!({ "so_1": song });
    segno.gives("GET queues/q_1?include=songs", &songs);
    let component = Component::new("updates");
    assert!(component.start(&segno));

    assert_eq!(component.update("connection")["state"], "online");
    let live = component.update("live");
    assert_eq!(live["queue"]["items"].as_array().unwrap().len(), 4);
    assert_eq!(live["blocks"], json!([{ "start": 0, "count": 3 }]));
    assert_eq!(live["queue"]["now"]["cover"], json!({ "id": "cv_1", "generated": false }));
    assert_eq!(live["place"], json!({ "ms": 1500, "running": false, "durationMs": 60000 }));
    let play_on: Vec<_> =
        live["playOn"].as_array().unwrap().iter().map(|device| &device["deviceId"]).collect();
    assert_eq!(play_on, ["d-1", "d-phone"], "this computer first, and none that is offline");
    assert_eq!(live["endOfQueue"], json!({ "stationId": "st_1", "name": "Radio" }));
    assert_eq!((&live["canGoNext"], &live["canGoBack"]), (&true.into(), &true.into()));

    let (mut colour, mut song) = (None, None);
    while colour.is_none() || song.is_none() {
        let update = component.updates.recv_timeout(PATIENCE).unwrap();
        match update["type"].as_str().unwrap() {
            "colour" => colour = Some(update["palette"]["raw"].clone()),
            "songs" => song = Some(update["songs"][0]["file"]["suffix"].clone()),
            _ => {}
        }
    }
    assert_eq!((colour, song), (Some("#102030".into()), Some("flac".into())));

    let own = json!({ "raw": "#000001", "text": "#000002", "onAccent": "#000003",
        "backdrop": { "color": "#000004", "strength": 0.5 } });
    let page = json!({ "own": { "cover": { "id": "cv_9", "generated": false }, "palette": own } });
    component.press(&json!({ "press": "showing", "page": page }));
    let colour = component.update("colour");
    assert_eq!((&colour["palette"], &colour["cover"]["id"]), (&own, &"cv_9".into()));

    segno.answers("PUT albums/al_1/rating", whole("400 No", "", r#"{"code":"invalid_request"}"#));
    component.press(&json!({ "press": "rate", "albumId": "al_1", "rating": 4, "was": 2 }));
    assert!(segno.asked("PUT albums/al_1/rating").ends_with(r#"{"rating":4}"#));
    assert_eq!(component.update("rated"), json!({ "type": "rated", "albumId": "al_1", "rating": 4 }));
    assert_eq!(component.update("rated")["rating"], 2, "back to what it was");
    assert_eq!(component.update("notice")["notice"], "notRated");

    segno.says(43, "library.changed", &json!({}));
    component.update("readPageAgain");
}

/// REQ-SES-04, REQ-SES-03: afterwards somebody else can sign in.
#[test]
fn a_refused_token_ends_the_session() {
    let segno = Segno::new();
    segno.answers("GET playlists/pl_1?include=songs", whole("401 No", "", r#"{"code":"unauthorized"}"#));
    let component = Component::online("signed-out", &segno);
    component.fails(&json!({ "ask": "playlist", "id": "pl_1" }));
    while component.update("connection")["state"] != "signedOut" {}

    segno.answers("POST auth/logout", whole("401 No", "", r#"{"code":"unauthorized"}"#));
    assert_eq!(component.asks(&json!({ "ask": "signOut" })), json!({ "revoked": true }));
    assert!(component.start(&segno));
    component.update("live");
}

/// REQ-SES-03.
#[test]
fn signing_out_revokes_the_token() {
    let segno = Segno::new();
    segno.answers("GET artists/ar_1?include=albums", Answer::Never);
    let component = Component::online("sign-out", &segno);
    assert!(component.request(5, &json!({ "ask": "artist", "id": "ar_1" })));
    segno.asked("GET artists/ar_1");
    assert!(component.request(6, &json!({ "ask": "signOut" })));
    let (read, out) = (component.answer(), component.answer());
    assert_eq!((read.0, read.1), (5, Failure::Cancelled as i32), "it needed the session");
    assert_eq!((out.0, out.1, out.2), (6, 0, json!({ "revoked": true })));
    assert!(segno.asked("POST auth/logout").contains(&format!("Bearer {TOKEN}")));
    assert_eq!(component.press(&json!({ "press": "play" })), 0, "nobody is signed in");
    assert_eq!(component.fails(&json!({ "ask": "playlists" })), Failure::Cancelled as i32);

    segno.answers("POST auth/logout", whole("503 No", "", ""));
    assert!(component.start(&segno));
    component.update("live");
    assert_eq!(
        component.asks(&json!({ "ask": "signOut" })),
        json!({ "revoked": false }),
        "it may still be valid"
    );
}

/// REQ-SES-03: a sign-in that was given up while it was on its way.
#[test]
fn a_token_that_nobody_started_can_be_revoked() {
    let segno = Segno::new();
    let component = Component::new("revoke");
    let revoke = json!({ "ask": "revoke", "address": segno.address, "token": "given-up" });
    assert_eq!(component.asks(&revoke), json!({ "revoked": true }));
    assert!(segno.asked("POST auth/logout").contains("Bearer given-up"));

    assert!(component.start(&segno));
    component.update("live");
    assert_eq!(component.asks(&revoke), json!({ "revoked": true }));
    assert!(segno.asked("POST auth/logout").contains("Bearer given-up"));
    assert_ne!(component.press(&json!({ "press": "play" })), 0, "whoever is signed in stays");
}

/// REQ-SES-03: the core ends slowly when Segno does not take the last place. The token goes nevertheless.
#[test]
fn a_slow_end_still_revokes() {
    let segno = Segno::new();
    let component = Component::online("sign-out-slow", &segno);
    let load = plays(&segno, &component);
    segno.answers("PATCH queues/q_1/playback", Answer::Never);
    assert!(component.event(0, number(&load["current"]["start"]), 0));
    segno.asked("PATCH queues/q_1/playback");
    assert!(component.request(2, &json!({ "ask": "signOut" })));
    component.command("stop");
    assert!(component.answers.try_recv().is_err(), "it still ends");
    assert_eq!(component.answer(), (2, 0, json!({ "revoked": true }), None));
    segno.asked("POST auth/logout");
}
/// REQ-CON-05, REQ-CON-10, REQ-QUE-10: every press of the header, and what Segno gets.
#[test]
fn presses_go_to_segno() {
    let segno = Segno::new();
    let done = json!({ "outcome": "applied" });
    for path in ["live/command", "live/edit", "live/transfer"] {
        segno.gives(&format!("POST {path}"), &done);
    }
    let component = Component::online("presses", &segno);
    let cases = [
        (json!({ "press": "play" }), json!({ "action": "play" })),
        (json!({ "press": "playHere" }), json!({ "action": "play", "target": "here" })),
        (json!({ "press": "pause" }), json!({ "action": "pause" })),
        (json!({ "press": "next" }), json!({ "action": "next" })),
        (json!({ "press": "previous" }), json!({ "action": "previous" })),
        (json!({ "press": "seek", "ms": 7000 }), json!({ "action": "seek", "positionMs": 7000 })),
        (
            json!({ "press": "jump", "index": 1, "songId": "so_2" }),
            json!({ "action": "jump", "index": 1, "songId": "so_2" }),
        ),
        (
            json!({ "press": "load", "what": { "album": "al_1" }, "index": 2, "ms": 9 }),
            json!({ "action": "load", "albumId": "al_1", "index": 2, "positionMs": 9 }),
        ),
        (
            json!({ "press": "load", "what": { "playlist": "pl_1" }, "index": 1 }),
            json!({ "action": "load", "playlistId": "pl_1", "index": 1, "positionMs": 0 }),
        ),
        (
            json!({ "press": "load", "what": { "station": "st_1" }, "index": 0 }),
            json!({ "action": "load", "stationId": "st_1" }),
        ),
        (
            json!({ "press": "load", "what": { "songs": { "ids": ["so_1"], "name": "Some" } }, "index": 0 }),
            json!({ "action": "load", "songIds": ["so_1"], "name": "Some", "index": 0, "positionMs": 0 }),
        ),
        (
            json!({ "press": "load", "what": { "artist": { "id": "ar_1", "order": "newest" } }, "index": 0 }),
            json!({ "action": "load", "artistId": "ar_1", "order": "newest", "shuffle": false }),
        ),
        (json!({ "press": "new" }), json!({ "action": "new" })),
        (json!({ "press": "switch", "queueId": "q_2" }), json!({ "action": "switch", "queueId": "q_2" })),
        (json!({ "press": "skipAlbum" }), json!({ "action": "skipAlbum" })),
        (json!({ "press": "dislike", "albumId": "al_1" }), json!({ "action": "dislike", "albumId": "al_1" })),
        (json!({ "press": "shuffle", "on": true }), json!({ "action": "shuffle", "on": true })),
        (json!({ "press": "repeat", "mode": "one" }), json!({ "action": "repeat", "mode": "one" })),
        (json!({ "press": "transfer", "deviceId": "d-phone" }), json!({ "toDeviceId": "d-phone" })),
        (
            json!({ "press": "append", "songs": { "ids": ["so_9"] } }),
            json!({ "op": "append", "songIds": ["so_9"] }),
        ),
        (
            json!({ "press": "playNext",
                "songs": { "artist": { "id": "ar_1", "order": "best", "shuffle": true } } }),
            json!({ "op": "playNext", "artistId": "ar_1", "order": "best", "shuffle": true }),
        ),
        (
            json!({ "press": "insert", "songs": { "ids": ["so_9"] }, "at": 1, "before": "so_1",
                "after": "so_2" }),
            json!({ "op": "insert", "songIds": ["so_9"], "at": 1, "songId": "so_2" }),
        ),
        (
            json!({ "press": "remove", "indices": [1, 2], "songIds": ["so_2", "so_3"] }),
            json!({ "op": "remove", "indices": [1, 2], "songIds": ["so_2", "so_3"] }),
        ),
        (
            json!({ "press": "move", "indices": [3], "songIds": ["so_4"], "to": 1 }),
            json!({ "op": "move", "indices": [3], "songIds": ["so_4"], "at": 1 }),
        ),
    ];
    for (press, expected) in cases {
        assert_ne!(component.press(&press), 0, "{press}");
        let request = segno.asked("POST live/");
        let body: Value = serde_json::from_str(request.split_once("\r\n\r\n").unwrap().1).unwrap();
        for (name, value) in expected.as_object().unwrap() {
            assert_eq!(&body[name], value, "{name} of {press} in {body}");
        }
        assert!(body["commandId"].is_string());
    }
    assert_ne!(component.press(&json!({ "press": "pauseHere" })), 0);
    let album = json!({ "album": "al_1" });
    let artist = json!({ "artist": { "id": "ar_1", "order": "best", "shufle": true } });
    for wrong in [
        json!({ "press": "fly" }),
        json!({ "press": "seek" }),
        json!({}),
        json!(7),
        // A slip in the C++ side must not start other music than the user chose.
        json!({ "press": "load", "what": album }),
        json!({ "press": "load", "what": album, "Index": 3 }),
        json!({ "press": "load", "what": album, "index": 3, "Ms": 9 }),
        json!({ "press": "load", "what": artist, "index": 0 }),
        json!({ "press": "load", "what": { "songs": { "ids": ["so_1"], "title": "Some" } }, "index": 0 }),
        json!({ "press": "play", "here": true }),
        json!({ "press": "showing", "page": { "own": { "color": null } } }),
    ] {
        assert_eq!(component.press(&wrong), 0, "{wrong}");
    }
}

fn lease() -> Value {
    json!({ "leaseId": "ls_1", "deviceId": "d-1", "deviceName": "PC", "renewMs": 30000,
        "grantedAt": "2026-12-22T04:00:00Z", "expiresAt": "2026-12-22T04:01:10Z" })
}

/// What Segno has to tell before this computer can play its queue.
fn has_songs(segno: &Segno) {
    let playing = queue("paused", &lease());
    let songs: serde_json::Map<_, _> = ["so_1", "so_2", "so_3", "so_4"]
        .iter()
        .map(|id| {
            let song = json!({ "id": id, "title": id, "durationMs": 60000, "file": { "suffix": "flac" },
                "replayGain": { "trackGainDb": -3.5, "trackPeak": 0.5 } });
            ((*id).to_owned(), song)
        })
        .collect();
    let mut with_songs = playing;
    with_songs["songs"] = songs.into();
    segno.gives("GET queues/q_1?include=songs", &with_songs);
    segno.gives("PATCH queues/q_1/playback", &queue("playing", &lease()));
    segno.answers("GET songs/so_1/stream", whole("200 OK", "etag: \"one\"\r\n", "0123456789"));
    segno.answers("GET songs/so_2/stream", Answer::Never);
}

/// Play, up to the command for foobar2000.
fn plays(segno: &Segno, component: &Component) -> Value {
    has_songs(segno);
    let answer = json!({ "outcome": "play_here", "lease": lease(), "queue": queue("paused", &lease()) });
    segno.gives("POST live/command", &answer);
    assert_ne!(component.press(&json!({ "press": "playHere" })), 0);
    component.command("load")
}

fn number(value: &Value) -> u64 {
    value.as_u64().unwrap()
}

/// FB-PLY-01, REQ-PLY-01, REQ-SND-01.
#[test]
fn foobar2000_is_the_player() {
    let segno = Segno::new();
    let component = Component::online("player", &segno);
    let load = plays(&segno, &component);
    let (current, next) = (&load["current"], &load["next"]);
    assert_eq!((&current["songId"], &next["songId"]), (&"so_1".into(), &"so_2".into()));
    assert_eq!(
        (&current["suffix"], &load["ms"], &load["why"]),
        (&"flac".into(), &1500.into(), &"pressed".into())
    );
    assert!(current["gainDb"].is_f64() && load["fadesIn"].is_boolean());

    let start = number(&current["start"]);
    unsafe {
        let stream = segno_stream_open(component.bridge, start);
        assert_eq!(segno_stream_size(stream), 10);
        let mut buffer = [0; 4];
        assert_eq!(segno_stream_read(stream, buffer.as_mut_ptr(), 4), 4);
        assert_eq!(&buffer, b"0123");
        assert!(segno_stream_seek(stream, 10));
        assert_eq!(segno_stream_read(stream, buffer.as_mut_ptr(), 4), 0, "the end");
        segno_stream_cancel(stream);
        assert_eq!(segno_stream_read(stream, buffer.as_mut_ptr(), 4), 0);
        segno_stream_close(stream);
        assert!(segno_stream_open(component.bridge, start + 99).is_null());

        // Tokio panics when somebody waits inside a callback. That stays in the DLL.
        let stream = segno_stream_open(component.bridge, number(&next["start"]));
        let read = segno.runtime.block_on(async { segno_stream_read(stream, buffer.as_mut_ptr(), 4) });
        assert_eq!(read, -1);
        segno_stream_close(stream);
    }

    assert!(component.event(3, 0, 0), "nothing follows");
    assert!(component.event(3, number(&next["start"]), 0));
    assert!(component.event(0, start, 0));
    let write = segno.asked("PATCH queues/q_1/playback");
    assert!(write.contains("ls_1") && write.contains(r#""state":"playing""#), "{write}");
    while component.update("live")["here"]["playing"] != true {}

    assert!(component.event(4, start, number(&next["start"])));
    while component.update("live")["here"]["songId"] != "so_2" {}
    assert!(
        component.event(1, number(&next["start"]), 2_000) && component.event(2, number(&next["start"]), 0)
    );
    assert!(!component.event(10, start, 0) && !component.event(4, start, 0) && !component.event(0, 0, 0));

    // Without an output that works.
    assert!(component.event(8, number(&next["start"]), 2_000));
    while component.update("notice")["notice"] != "noOutput" {}
}

/// REQ-SND-10: foobar2000 stays in the file that it opened, and may have to read on in it.
#[test]
fn a_song_that_was_often_paused_can_still_be_read() {
    let segno = Segno::new();
    let component = Component::online("pauses", &segno);
    let load = plays(&segno, &component);
    let first = number(&load["current"]["start"]);
    let (mut last, mut next) = (first, 0);
    for round in 0..20 {
        assert!(component.event(0, last, 0));
        while component.update("live")["here"]["playing"] != true {}
        assert_ne!(component.press(&json!({ "press": "pause" })), 0);
        component.command("fadeOut");
        while component.update("live")["here"]["playing"] == true {}
        assert_ne!(component.press(&json!({ "press": "playHere" })), 0);
        let load = component.command("load");
        (last, next) = (number(&load["current"]["start"]), number(&load["next"]["start"]));
        assert!(last > first, "round {round}");
    }
    unsafe {
        for start in [first, last, next] {
            let stream = segno_stream_open(component.bridge, start);
            assert!(!stream.is_null(), "{start} of {first}, {last}, {next}");
            segno_stream_close(stream);
        }
        let old = number(&load["next"]["start"]);
        assert!(segno_stream_open(component.bridge, old).is_null(), "others are forgotten");
    }
}

/// REQ-SND-07, REQ-PLY-01: the three ways a song can come to its end here.
#[test]
fn a_song_ends_in_the_way_foobar2000_says() {
    let heard = |name: &str, kind: i32| {
        let segno = Segno::new();
        let component = Component::online(name, &segno);
        let load = plays(&segno, &component);
        let start = number(&load["current"]["start"]);
        assert!(component.event(0, start, 0));
        segno.asked("PATCH queues/q_1/playback");
        while component.update("live")["here"]["playing"] != true {}
        assert!(component.event(kind, start, 2_000));
        (segno, component)
    };
    let (_segno, ended) = heard("ended", 5);
    assert_eq!(
        ended.command("load")["current"]["songId"],
        "so_2",
        "the next one, though it was not prepared"
    );
    assert!(!ended.updates.try_iter().any(|update| update["type"] == "notice"));

    let (_segno, unplayable) = heard("unplayable", 6);
    assert_eq!(unplayable.command("load")["current"]["songId"], "so_2");
    let notice = unplayable.update("notice");
    assert_eq!((&notice["notice"], &notice["about"]), (&"skipped".into(), &"so_1".into()));

    let (segno, broken) = heard("broken", 7);
    broken.command("stop");
    assert_eq!(broken.update("notice")["notice"], "brokeOff");
    assert!(segno.asked("PATCH queues/q_1/playback").contains(r#""state":"paused""#));
}

/// Play On from another device to this one (§7.9.7). `expires`: the seconds of 04:00, when Segno sent it at 0.1.
fn takes_over(segno: &Segno, id: u64, expires: &str) {
    comes_from_the_phone(segno, id, "takeover", expires);
}

fn comes_from_the_phone(segno: &Segno, id: u64, action: &str, expires: &str) {
    let command = json!({ "commandId": "c_9", "queueId": "q_1", "action": action, "version": 7, "args": {},
        "lease": lease(), "playback": { "currentIndex": 0, "songId": "so_1", "positionMs": 1500 },
        "from": { "deviceId": "d-phone", "deviceName": "Phone" },
        "expiresAt": format!("2026-12-22T04:00:{expires}Z") });
    segno.says(id, "queue.command", &command);
}

/// The write that tells Segno of a start.
const CONFIRMS: &str = "PATCH queues/q_1/playback";

/// §7.9.9, §2.4: the other device plays on, so this one is silent at once.
#[test]
fn a_takeover_that_segno_refuses_falls_silent_at_once() {
    let segno = Segno::new();
    let component = Component::online("takeover-refused", &segno);
    has_songs(&segno);
    let refusal = r#"{"code":"precondition_required"}"#;
    segno.answers(CONFIRMS, whole("428 Precondition Required", "", refusal));
    takes_over(&segno, 43, "05.100");
    let load = component.command("load");
    let began = Instant::now();
    assert!(component.event(0, number(&load["current"]["start"]), 0));
    component.command("stop");
    assert!(began.elapsed() < Duration::from_secs(1), "{:?}", began.elapsed());
    let write = segno.asked(CONFIRMS).to_lowercase();
    for part in ["segno-lease: ls_1", "segno-command: c_9", r#""state":"playing""#] {
        assert!(write.contains(part), "{part} in {write}");
    }
}

/// §7.9.7, §7.9.9: Segno gives the takeover up after 6 s, and a pause would confirm it.
#[test]
fn a_takeover_without_an_answer_is_refused_in_time() {
    let segno = Segno::new();
    let component = Component::online("takeover-unanswered", &segno);
    has_songs(&segno);
    segno.answers(CONFIRMS, Answer::Never);
    let began = Instant::now();
    takes_over(&segno, 43, "05.100");
    let start = number(&component.command("load")["current"]["start"]);
    assert!(component.event(0, start, 0));
    assert!(segno.asked(CONFIRMS).contains(r#""state":"playing""#));
    segno.answers(CONFIRMS, whole("409 Conflict", "", r#"{"code":"lease_lost"}"#));

    // It is heard, so foobar2000 tells its place. Without that the core takes the output for broken.
    let command = (0..80).find_map(|tenth| {
        component.event(1, start, 1_500 + tenth * 100);
        component.player.recv_timeout(Duration::from_millis(100)).ok()
    });
    assert_eq!(command.unwrap()["do"], "stop");
    assert!(began.elapsed() < Duration::from_millis(6_500), "{:?}", began.elapsed());
    let refusal = segno.asked(CONFIRMS).to_lowercase();
    for part in ["segno-lease: ls_1", "segno-command: c_9", "segno-command-error: cannot_play", "heartbeat"] {
        assert!(refusal.contains(part), "{part} in {refusal}");
    }
    thread::sleep(Duration::from_millis(300));
    assert!(!lock(&segno.state.asked).iter().any(|request| request.starts_with(CONFIRMS)), "no pause");
}

/// §7.9.8: a command from before a reconnect.
#[test]
fn a_takeover_that_has_expired_starts_nothing() {
    let segno = Segno::new();
    let component = Component::online("takeover-expired", &segno);
    has_songs(&segno);
    takes_over(&segno, 43, "00.099");
    assert!(component.player.recv_timeout(Duration::from_millis(500)).is_err());
    takes_over(&segno, 44, "05.100");
    component.command("load");
}

/// FB-PLY-04, REQ-PLY-16: foobar2000 hears why a song starts, and Segno that it is busy. The user hears nothing.
#[test]
fn a_start_from_elsewhere_can_be_refused() {
    for (action, why) in [("takeover", "playOn"), ("play", "asked")] {
        let segno = Segno::new();
        let component = Component::online(&format!("busy-{action}"), &segno);
        has_songs(&segno);
        comes_from_the_phone(&segno, 43, action, "05.100");
        let load = component.command("load");
        assert_eq!(load["why"], why);
        assert!(component.event(9, number(&load["current"]["start"]), 0));
        let refusal = segno.asked(CONFIRMS).to_lowercase();
        for part in ["segno-lease: ls_1", "segno-command: c_9", "segno-command-error: cannot_play"] {
            assert!(refusal.contains(part), "{part} in {refusal}");
        }
        thread::sleep(Duration::from_millis(200));
        let told = component.updates.try_iter().any(|update| update["type"] == "notice");
        let starts = component.player.try_iter().any(|command| command["do"] == "load");
        assert!(!told && !starts, "no notice and no other song");
    }
}

/// REQ-CON-14: every press has a number, and one word about what became of it.
#[test]
fn a_press_says_what_became_of_it() {
    let segno = Segno::new();
    let component = Component::online("pressed", &segno);
    let becomes = |press: &Value| {
        let number = component.press(press);
        let pressed = component.update("pressed");
        assert_eq!(pressed["press"], number, "{press}");
        (number, pressed["outcome"].clone())
    };
    segno.gives("POST live/command", &json!({ "outcome": "applied" }));
    let shuffle = json!({ "press": "shuffle", "on": true });
    assert_eq!(becomes(&shuffle), (1, "done".into()));
    segno.answers("POST live/command", whole("409 No", "", r#"{"code":"end_of_queue"}"#));
    assert_eq!(becomes(&json!({ "press": "next" })), (2, "failed".into()));
    segno.answers("POST live/command", Answer::Never);
    component.press(&shuffle);
    segno.asked("POST live/command");
    component.press(&json!({ "press": "tryAgain" }));
    assert_eq!(component.press(&shuffle), 4, "the others have no number");
}

/// REQ-CON-13: the core reads the songs of an album or a playlist itself, and says when it cannot.
#[test]
fn an_album_goes_into_the_queue_with_its_songs() {
    let segno = Segno::new();
    segno.gives("POST live/edit", &json!({ "outcome": "applied" }));
    segno.gives(
        "GET albums/al_1?include=songs",
        &json!({ "album": { "id": "al_1" }, "songs": [{ "id": "so_8" }, { "id": "so_9" }] }),
    );
    segno.answers("GET playlists/pl_9?include=songs", whole("404 No", "", r#"{"code":"not_found"}"#));
    let component = Component::online("album-edit", &segno);
    component.press(&json!({ "press": "append", "songs": { "album": "al_1" } }));
    assert!(segno.asked("POST live/edit").contains(r#""songIds":["so_8","so_9"]"#));
    component.press(&json!({ "press": "playNext", "songs": { "playlist": "pl_9" } }));
    let notice = component.update("notice");
    assert_eq!((&notice["notice"], &notice["reason"]), (&"notAdded".into(), &"gone".into()));
}

/// REQ-SES-09.
#[test]
fn versions_that_do_not_fit_are_told() {
    let segno = Segno::new();
    segno.gives("GET server", &json!({ "id": "s-1", "apiVersions": [2] }));
    let component = Component::new("versions");
    assert!(component.start(&segno));
    assert_eq!(component.update("versions")["versions"], "appTooOld");
}

/// FB-UI-03, REQ-BRW-13.
#[test]
fn a_waveform_comes_when_segno_has_it() {
    let segno = Segno::new();
    let answers = |items: Value, pending: Value, missing: Value| {
        let answer = json!({ "items": items, "pending": pending, "missing": missing });
        segno.gives("POST batch/waveforms", &answer);
    };
    let component = Component::online("waveform", &segno);
    let waveform = json!({ "ask": "waveform", "songId": "so_1" });
    answers(json!({}), json!([]), json!(["so_1"]));
    assert_eq!(component.fails(&waveform), Failure::Gone as i32, "Segno has none");

    answers(json!({}), json!(["so_1"]), json!([]));
    assert!(component.request(1, &waveform));
    segno.asked("POST batch/waveforms");
    segno.asked("POST batch/waveforms");
    assert!(component.answers.recv_timeout(Duration::from_millis(300)).is_err(), "Segno computes it");
    // Version 2 and 200 values: all of them 0.
    let data = format!("AAAAAgAAAMg{}", "A".repeat(1078 - 11) + "==");
    answers(json!({ "so_1": { "data": data } }), json!([]), json!([]));
    segno.says(43, "media.ready", &json!({ "kind": "waveform", "ids": ["so_1"] }));
    let (_, status, values, _) = component.answer();
    assert_eq!((status, values), (0, json!([0.0; 200].to_vec())));
}

/// A late event of the session before is not taken for one of the new session.
#[test]
fn starts_are_never_the_same_again() {
    let segno = Segno::new();
    let component = Component::online("starts", &segno);
    let first = number(&plays(&segno, &component)["current"]["start"]);
    component.asks(&json!({ "ask": "signOut" }));
    while component.player.try_recv().is_ok() {}
    assert!(!component.event(0, first, 0));
    assert!(component.start(&segno));
    component.update("live");
    let second = number(&plays(&segno, &component)["current"]["start"]);
    assert_ne!(first, second);
    assert!(!component.event(0, first, 0) && component.event(0, second, 0));
}

/// REQ-BRW-02 to 06, REQ-BRW-12, REQ-QUE-05, REQ-QUE-07.
#[test]
fn pages_read_what_segno_has() {
    let segno = Segno::new();
    let component = Component::online("pages", &segno);
    let album = |id: &str| {
        json!({ "id": id, "name": "Blue", "letter": "B", "userRating": 3,
        "releaseTypes": ["ep"], "resume": { "targetId": id, "songId": "so_1", "index": 1, "positionMs": 5 } })
    };
    let list = |items: Value, total: usize| json!({ "items": items, "total": total, "generation": "g" });
    let (artist, song) =
        (json!({ "id": "ar_1", "name": "Ann" }), json!({ "id": "so_1", "title": "One", "albumId": "al_1" }));
    let playlist =
        json!({ "id": "pl_1", "name": "Mix", "owner": { "id": "u_1", "name": "alice" }, "version": 3 });
    let first_albums = list(json!([album("al_1")]), 2);
    for order in ["name", "added", "released", "highlights"] {
        segno.gives(&format!("GET albums?sort={order}&{FIELDS}&limit=120&offset=0"), &first_albums);
        segno.gives(&format!("GET albums?sort={order}&{FIELDS}&limit=9"), &first_albums);
    }
    segno.gives(&format!("GET albums?sort=recent&{FIELDS}&limit=9"), &first_albums);
    segno.gives("GET artists?sort=name&limit=120&offset=0", &list(json!([artist]), 1));
    segno.gives("GET artists?sort=recent&limit=24", &list(json!([artist]), 1));
    segno.gives("GET playlists?sort=name&limit=120&offset=0", &list(json!([playlist]), 1));
    segno.gives("GET albums/al_1?include=songs", &json!({ "album": album("al_1"), "songs": [song] }));
    segno.gives("GET artists/ar_1?include=albums", &json!({ "artist": artist, "albums": [album("al_1")] }));
    segno.gives("GET playlists/pl_1?include=songs", &json!({ "playlist": playlist, "songs": [song] }));
    let found = json!({ "artists": list(json!([artist]), 1), "songs": list(json!([song]), 40) });
    segno.gives("GET search?q=one&types=artist,album,song&limit=20&offset=0", &found);
    segno.gives(
        "GET search?q=one&types=song&limit=100&offset=20",
        &json!({ "songs": list(json!([song]), 40) }),
    );
    segno.gives(
        "GET autodj/stations",
        &json!({ "stations": [{ "id": "st_1", "name": "Radio", "albumCount": 4 }] }),
    );
    segno.gives("GET server", &json!({ "id": "s-1", "software": { "name": "Segno", "version": "1.2" } }));
    segno.gives("POST live/save-as-playlist", &playlist);
    segno.answers("DELETE playlists/pl_1", whole("409 No", "", r#"{"code":"version_conflict"}"#));
    segno.answers("DELETE autodj/st_1/dislikes/al_1", whole("204 No Content", "", ""));

    let start = component.asks(&json!({ "ask": "albumsStart", "order": "title" }));

    assert_eq!(start["headings"], json!([{ "start": 0, "kind": "letter", "letter": "B" }]));
    let first = &start["albums"][0];
    assert_eq!((&first["resume"]["positionMs"], &first["userRating"]), (&5.into(), &3.into()));
    for (order, heading) in [
        ("added", "unknownDate"),
        ("released", "year"),
        ("bestNew", "year"),
        ("title", "letter"),
        ("played", "unknownDate"),
    ] {
        let shelf = component.asks(&json!({ "ask": "firstAlbums", "order": order, "count": 9 }));
        assert_eq!(shelf["headings"][0]["kind"], heading, "{order}");
    }
    segno.gives(
        &format!("GET albums?sort=name&{FIELDS}&limit=120&offset=0"),
        &list(json!([album("al_1")]), 1),
    );
    let one = |ask: Value, place: &str, expected: Value| {
        let answer = component.asks(&ask);
        assert_eq!(answer.pointer(place), Some(&expected), "{place} of {ask} in {answer}");
    };
    one(json!({ "ask": "albums", "order": "title" }), "/albums/0/id", "al_1".into());
    one(json!({ "ask": "artistsStart" }), "/0/id", "ar_1".into());
    one(json!({ "ask": "artists" }), "/0/name", "Ann".into());
    one(json!({ "ask": "recentArtists", "count": 24 }), "/0/id", "ar_1".into());
    one(json!({ "ask": "playlists" }), "/0/owner/name", "alice".into());
    one(json!({ "ask": "album", "id": "al_1" }), "/songs/0/title", "One".into());
    one(json!({ "ask": "artist", "id": "ar_1" }), "/albums/0/id", "al_1".into());
    one(json!({ "ask": "artist", "id": "ar_1" }), "/sections", json!(["eps"]));
    one(json!({ "ask": "playlist", "id": "pl_1" }), "/playlist/version", 3.into());
    one(json!({ "ask": "search", "text": "one" }), "/best", "songs".into());
    one(
        json!({ "ask": "searchMore", "text": "one", "kind": "songs", "offset": 20, "count": 100 }),
        "/total/songs",
        40.into(),
    );
    one(json!({ "ask": "stations" }), "/0/albumCount", 4.into());
    one(json!({ "ask": "server" }), "/version", "1.2".into());
    one(json!({ "ask": "saveQueue", "name": "Mix", "queueId": "q_1" }), "/id", "pl_1".into());
    one(json!({ "ask": "deletePlaylist", "id": "pl_1", "version": 2 }), "/deleted", false.into());
    one(json!({ "ask": "undoDislike", "stationId": "st_1", "albumId": "al_1" }), "", json!({}));

    segno.answers("GET albums/al_9?include=songs", whole("404 No", "", r#"{"code":"not_found"}"#));
    assert_eq!(component.fails(&json!({ "ask": "album", "id": "al_9" })), Failure::Gone as i32);
    segno.gives("GET albums/al_8?include=songs", &json!(7));
    assert_eq!(component.fails(&json!({ "ask": "album", "id": "al_8" })), Failure::Failed as i32);
    assert_eq!(component.fails(&json!({ "ask": "album", "id": "al_7" })), Failure::NoAnswer as i32);
}

/// `written.json` has what the bridge writes, and the tests of the C++ side read it (`foo_segno/tests/segno_written.cpp`).
/// So neither side can rename a member alone.
#[test]
fn the_component_reads_what_is_written() {
    let segno = Segno::new();
    let accent = json!({ "raw": "#102030", "text": "#ffffff", "onAccent": "#000001",
        "backdrop": { "color": "#000010", "strength": 0.5 } });
    let by = json!([{ "text": "Ann", "artistId": "ar_1" }]);
    let phone = json!({ "deviceId": "d-phone", "deviceName": "Phone", "kind": "phone" });
    let album = json!({ "id": "al_1", "name": "Blue", "letter": "B", "artistName": "Ann", "credit": by,
        "year": 2024, "originalReleaseDate": { "year": 1999, "month": 5 }, "genres": ["Folk"], "recordLabel": "Label",
        "catalogNumber": "C 1", "edition": { "title": "Remaster" }, "media": "CD", "audioFormat": "FLAC 16/44.1",
        "songCount": 4, "durationMs": 240000, "discs": [{ "disc": 1, "title": "Side" }],
        "cover": { "id": "cv_1" }, "accent": accent, "createdAt": "2026-12-22T04:00:01Z", "userRating": 3,
        "playCount": 6, "lastListenedAt": "2026-12-22T04:00:02Z", "progress": "unfinished",
        "resume": { "targetId": "al_1", "songId": "so_2", "index": 1, "positionMs": 30000,
            "songDurationMs": 60000, "updatedBy": phone } });
    let song = json!({ "id": "so_1", "title": "One", "albumId": "al_1", "albumName": "Blue", "artistName": "Ann",
        "albumArtistName": "Ann and Ben", "credit": by, "track": 7, "disc": 1, "year": 2024,
        "durationMs": 60000, "cover": { "id": "cv_1" }, "file": { "suffix": "flac" } });
    let artist =
        json!({ "id": "ar_1", "name": "Ann", "letter": "A", "albumCount": 2, "cover": { "id": "cv_2" } });
    let playlist = json!({ "id": "pl_1", "name": "Mix", "comment": "For the road", "songCount": 9,
        "durationMs": 540000, "accent": accent, "owner": { "id": "u_1", "name": "alice" }, "readOnly": true,
        "version": 3, "mosaic": [{ "id": "cv_1" }] });
    let list = |item: &Value, total: usize| json!({ "items": [item], "total": total, "generation": "g" });
    segno.gives(&format!("GET albums?sort=name&{FIELDS}&limit=9"), &list(&album, 1));
    segno.gives("GET albums/al_1?include=songs", &json!({ "album": album, "songs": [song] }));
    segno.gives("GET artists/ar_1?include=albums", &json!({ "artist": artist, "albums": [album] }));
    segno.gives("GET playlists/pl_1?include=songs", &json!({ "playlist": playlist, "songs": [song] }));
    segno.gives("GET playlists?sort=name&limit=120&offset=0", &list(&playlist, 1));
    segno.gives("GET artists?sort=name&limit=120&offset=0", &list(&artist, 1));
    let found = json!({ "artists": list(&artist, 1), "albums": list(&album, 30),
        "songs": list(&song, 40) });
    segno.gives("GET search?q=one&types=artist,album,song&limit=20&offset=0", &found);
    let station =
        json!({ "id": "st_1", "name": "Radio", "summary": "All of it", "icon": "heart", "albumCount": 4 });
    segno.gives("GET autodj/stations", &json!({ "stations": [station] }));
    segno.answers("DELETE playlists/pl_1", whole("409 No", "", r#"{"code":"version_conflict"}"#));
    let run = |name: &str, cover: &str, start: usize, count: usize| {
        let cover = json!({ "id": cover });
        json!({ "albumId": name, "albumName": name, "cover": cover, "start": start, "count": count })
    };
    let earlier = json!({ "id": "q_2", "name": "Sunday", "currentIndex": 3, "itemCount": 5,
        "playedAt": "2026-12-22T04:00:03Z", "playedBy": phone,
        "runs": [run("Blue", "cv_1", 0, 2), run("Red", "cv_2", 2, 3)] });
    segno.gives("GET queues?fields=runs&limit=50", &list(&earlier, 1));
    segno.gives("GET covers/cv_1/accent", &accent);
    let mut lost = view();
    lost["lastPlayer"] = json!({ "deviceId": "d-off", "deviceName": "Old", "kind": "car", "online": false,
        "state": "dropped" });
    for (name, value) in [("station", "st_1"), ("playlistId", "pl_1"), ("repeat", "all")] {
        lost["queue"][name] = value.into();
    }
    lost["queue"]["shuffle"] = true.into();
    for (name, value) in [("artistName", "Ann"), ("artistId", "ar_1"), ("albumName", "Blue")] {
        lost["queue"]["now"][name] = value.into();
    }
    lost["queue"]["now"]["year"] = 2024.into();
    lost["queue"]["now"]["albumRating"] = 3.into();
    let mut songs = queue("paused", &Value::Null);
    songs["songs"] = json!({ "so_1": song });
    segno.gives("GET queues/q_1?include=songs", &songs);
    lock(&segno.state.greeting)[1] = frame(42, "live.updated", &lost);

    let component = Component::new("written");
    assert!(component.start(&segno));
    let mut written = serde_json::Map::new();
    let first = ["connection", "live", "songs", "queues", "colour"];
    while !first.iter().all(|kind| written.contains_key(*kind)) {
        let update = component.updates.recv_timeout(PATIENCE).unwrap();
        let kind = update["type"].as_str().unwrap().to_owned();
        written.entry(kind).or_insert(update);
    }
    for ask in [
        json!({ "ask": "firstAlbums", "order": "title", "count": 9 }),
        json!({ "ask": "artists" }),
        json!({ "ask": "playlists" }),
        json!({ "ask": "album", "id": "al_1" }),
        json!({ "ask": "artist", "id": "ar_1" }),
        json!({ "ask": "playlist", "id": "pl_1" }),
        json!({ "ask": "search", "text": "one" }),
        json!({ "ask": "stations" }),
        json!({ "ask": "deletePlaylist", "id": "pl_1", "version": 2 }),
    ] {
        written.insert(ask["ask"].as_str().unwrap().to_owned(), component.asks(&ask));
    }
    segno.answers("POST live/edit", whole("409 No", "", r#"{"code":"index_mismatch"}"#));
    component.press(&json!({ "press": "remove", "indices": [0], "songIds": ["so_1"] }));
    written.insert("notice".into(), component.update("notice"));
    written.insert("pressed".into(), component.update("pressed"));
    component.press(&json!({ "press": "rate", "albumId": "al_1", "rating": 4, "was": 3 }));
    written.insert("rated".into(), component.update("rated"));

    // Playing here. What is another number each time gets one of its own.
    let mut load = plays(&segno, &component);
    assert!(component.event(0, number(&load["current"]["start"]), 0));
    (load["current"]["start"], load["next"]["start"]) = (1.into(), 2.into());
    written.insert("load".into(), load);
    segno.asked("PATCH queues/q_1/playback");
    let mut now = view();
    now["queue"] = queue("playing", &lease());
    now["devices"][2]["isHolder"] = true.into();
    segno.says(43, "live.updated", &now);
    let mut playing = component.update("live");
    while playing["here"]["playing"] != true || playing["queue"]["lease"].is_null() {
        playing = component.update("live");
    }
    (playing["here"]["ms"], playing["place"]["ms"]) = (1600.into(), 1500.into());
    written.insert("playing".into(), playing);

    let kept: Value = serde_json::from_str(include_str!("../written.json")).unwrap();
    let lines: Vec<_> = written.iter().map(|(name, value)| format!("\"{name}\": {value}")).collect();
    assert!(kept == Value::Object(written), "written.json should have:\n{{\n{}\n}}", lines.join(",\n"));
}

/// REQ-BRW-11.
#[test]
fn covers_come_as_bytes_and_stay_on_disk() {
    let segno = Segno::new();
    segno.gives("GET server", &json!({ "id": "s-1", "covers": { "sizes": [192, 472], "version": "7" } }));
    segno.answers("GET covers/cv_1?size=192&v=7", whole("200 OK", "", "picture"));
    let component = Component::online("covers", &segno);
    let cover = |again: bool| {
        let request = json!({ "ask": "cover", "cover": { "id": "cv_1" }, "pixels": 100, "again": again });
        assert!(component.request(3, &request));
        component.answer()
    };
    assert_eq!(cover(false), (3, 0, Value::Null, Some(b"picture".to_vec())));
    segno.answers("GET covers/cv_1?size=192&v=7", whole("200 OK", "", "new one"));
    assert_eq!(cover(false).3.unwrap(), b"picture", "from this computer");
    assert_eq!(cover(true).3.unwrap(), b"new one");
}

#[test]
fn a_request_has_one_answer() {
    let segno = Segno::new();
    segno.answers("GET albums/al_1?include=songs", Answer::Never);
    let component = Component::online("one-answer", &segno);
    let album = json!({ "ask": "album", "id": "al_1" });
    assert!(component.request(7, &album) && !component.request(7, &album), "a number in use");
    segno.asked("GET albums/al_1");
    for wrong in [json!({ "ask": "everything" }), json!({ "ask": "playlists", "count": 3 })] {
        assert!(!component.request(8, &wrong), "{wrong}");
    }
    component.close();
    assert_eq!(component.answer().0, 7);
    assert!(component.answers.try_recv().is_err());
}

struct Opened(*mut SongStream);
// SAFETY: one thread reads, and `segno_stream_cancel` may come from any.
unsafe impl Send for Opened {}

/// Reads until it breaks, on a thread of its own.
fn reads(stream: *mut SongStream) -> mpsc::Receiver<i64> {
    let (stream, (done, read)) = (Opened(stream), mpsc::channel());
    thread::spawn(move || {
        let stream = stream;
        let _ = done.send(unsafe { segno_stream_read(stream.0, [0; 4].as_mut_ptr(), 4) });
    });
    read
}

#[test]
fn a_song_that_does_not_come_can_be_cancelled() {
    let segno = Segno::new();
    let component = Component::online("stream-cancel", &segno);
    let next = number(&plays(&segno, &component)["next"]["start"]);
    let stream = unsafe { segno_stream_open(component.bridge, next) };
    let read = reads(stream);
    assert!(read.recv_timeout(Duration::from_millis(300)).is_err(), "it waits");
    unsafe { segno_stream_cancel(stream) };
    assert_eq!(read.recv_timeout(Duration::from_secs(1)), Ok(-1));
    unsafe { segno_stream_close(stream) };
}

/// FB-Q-03: with a request, a sign-out, a song and a press that Segno never answers.
#[test]
fn it_ends_in_time_when_segno_does_not_answer() {
    let segno = Segno::new();
    let component = Component::online("quit", &segno);
    let load = plays(&segno, &component);
    assert!(component.event(0, number(&load["current"]["start"]), 0));
    segno.asked("PATCH queues/q_1/playback");
    for silent in ["PATCH queues/q_1/playback", "GET albums/al_1?include=songs", "POST live/command"] {
        segno.answers(silent, Answer::Never);
    }
    let requests = 20;
    for number in 0..requests {
        assert!(component.request(number, &json!({ "ask": "album", "id": "al_1" })));
    }
    component.press(&json!({ "press": "shuffle", "on": true }));
    let stream = unsafe { segno_stream_open(component.bridge, number(&load["next"]["start"])) };
    segno.asked("GET songs/so_2/stream");
    let read = reads(stream);

    let began = Instant::now();
    assert!(component.close());
    assert!(began.elapsed() < Duration::from_secs(2), "{:?}", began.elapsed());
    let mut answered: Vec<_> = component.answers.try_iter().map(|answer| (answer.0, answer.1)).collect();
    answered.sort_unstable();
    assert_eq!(answered, (0..requests).map(|number| (number, Failure::Cancelled as i32)).collect::<Vec<_>>());
    assert_eq!(read.recv_timeout(PATIENCE), Ok(-1));
    unsafe { segno_stream_close(stream) };

    // Later calls do nothing, and nothing is heard any more.
    while component.updates.try_recv().is_ok() || component.player.try_recv().is_ok() {}
    segno.says(43, "library.changed", &json!({}));
    assert!(!component.request(99, &json!({ "ask": "playlists" })) && !component.start(&segno));
    assert!(component.press(&json!({ "press": "play" })) == 0 && component.close());
    thread::sleep(Duration::from_millis(100));
    assert!(component.updates.try_recv().is_err() && component.player.try_recv().is_err());
    assert!(component.answers.try_recv().is_err());
}

#[test]
fn a_sign_out_does_not_hold_up_the_end() {
    let segno = Segno::new();
    segno.answers("POST auth/logout", Answer::Never);
    let component = Component::online("quit-sign-out", &segno);
    assert!(component.request(1, &json!({ "ask": "signOut" })));
    segno.asked("POST auth/logout");
    let began = Instant::now();
    assert!(component.close());
    assert!(began.elapsed() < Duration::from_secs(2), "{:?}", began.elapsed());
    assert_eq!(component.answer().1, Failure::Cancelled as i32);
}

/// A component whose first update does not return until `go_on` is dropped.
struct Hanging {
    component: Component,
    is_inside: mpsc::Receiver<()>,
    go_on: mpsc::Sender<()>,
}

impl Hanging {
    fn new(name: &str, segno: &Segno) -> Self {
        type Context = (Heard, mpsc::Sender<()>, Mutex<mpsc::Receiver<()>>);
        fn context<'a>(context: *mut c_void) -> &'a Context {
            // SAFETY: from below, which never frees it.
            unsafe { &*context.cast::<Context>() }
        }
        extern "C" fn hangs(place: *mut c_void, _: *const c_char) {
            let (_, inside, go_on) = context(place);
            let _ = inside.send(());
            let _ = lock(go_on).recv();
        }
        extern "C" fn quiet(_: *mut c_void, _: *const c_char) {}
        extern "C" fn answers(
            place: *mut c_void,
            number: u64,
            status: i32,
            json: *const c_char,
            _: *const u8,
            _: usize,
        ) {
            let _ = context(place).0.answers.send((number, status, read(json), None));
        }
        let ((inside, is_inside), (go_on, waits)) = (mpsc::channel(), mpsc::channel());
        let component = Component::given(name, &"install-1".into(), |heard| Given {
            context: Box::into_raw(Box::new((heard, inside, Mutex::new(waits)))).cast(),
            update: Some(hangs),
            player: Some(quiet),
            answer: Some(answers),
        });
        assert!(component.start(segno));
        is_inside.recv_timeout(PATIENCE).unwrap();
        Self { component, is_inside, go_on }
    }

    fn close(&self, longest_ms: u32) -> bool {
        unsafe { segno_close(self.component.bridge, longest_ms) }
    }
}

/// Nothing of C++ is called any more once `segno_close` has said so, and it says each time when something still is.
#[test]
fn a_callback_that_hangs_is_told() {
    let segno = Segno::new();
    let hanging = Hanging::new("hangs", &segno);
    assert!(!hanging.close(300));
    assert!(!hanging.close(100), "it still hangs");
    drop(hanging.go_on);
    assert!(unsafe { segno_close(hanging.component.bridge, 1_900) });
    assert!(hanging.is_inside.try_recv().is_err(), "no other one began");
}

/// The same when its session has ended before.
#[test]
fn a_callback_that_hangs_through_a_sign_out_is_told() {
    let segno = Segno::new();
    let hanging = Hanging::new("hangs-sign-out", &segno);
    assert_eq!(hanging.component.asks(&json!({ "ask": "signOut" })), json!({ "revoked": true }));
    assert!(!hanging.close(100));
    drop(hanging.go_on);
    assert!(unsafe { segno_close(hanging.component.bridge, 1_900) });
}

/// Two sign-outs of one session: the later one must not take the next session away.
#[test]
fn a_late_sign_out_leaves_the_next_session_alone() {
    let segno = Segno::new();
    // The hanging callback holds both up, each for the time it has.
    let hanging = Hanging::new("two-sign-outs", &segno);
    let component = &hanging.component;
    assert!(component.request(1, &json!({ "ask": "signOut" })));
    thread::sleep(Duration::from_millis(700));
    assert!(component.request(2, &json!({ "ask": "signOut" })));
    assert_eq!(component.answer().0, 1);
    assert!(component.start(&segno));
    let second = component.answer();
    assert_eq!((second.0, second.1), (2, 0));
    assert_ne!(component.press(&json!({ "press": "pauseHere" })), 0, "still signed in");
    drop(hanging.go_on);
}

#[test]
fn nothing_and_nonsense_are_refused() {
    unsafe {
        let null = std::ptr::null_mut();
        assert!(segno_open(std::ptr::null(), std::ptr::null()).is_null());
        let config = json!({ "installId": "i", "name": "PC", "version": "0.1", "folder": ROOT.join("none") });
        for missing in 0..3 {
            let mut callbacks = Given {
                context: std::ptr::null_mut(),
                update: Some(on_update),
                player: Some(on_player),
                answer: Some(on_answer),
            };
            match missing {
                0 => callbacks.update = None,
                1 => callbacks.player = None,
                _ => callbacks.answer = None,
            }
            assert!(segno_open(text(&config).as_ptr(), &callbacks).is_null(), "{missing}");
        }
        assert!(!segno_start(null, std::ptr::null()) && segno_press(null, std::ptr::null()) == 0);
        assert!(!segno_request(null, 1, std::ptr::null()) && segno_close(null, 0));
        assert!(!segno_player_event(null, 0, 1, 0) && segno_stream_open(null, 1).is_null());
        let stream = std::ptr::null_mut();
        assert_eq!((segno_stream_size(stream), segno_stream_read(stream, std::ptr::null_mut(), 1)), (-1, -1));
        assert!(!segno_stream_seek(stream, 0));
        segno_stream_cancel(stream);
        segno_stream_close(stream);
    }
    let component = Component::new("nonsense");
    let wrong = CString::new("{").unwrap();
    assert!(!unsafe { segno_start(component.bridge, wrong.as_ptr()) });
    let sign_in = json!({ "address": "ftp://music.example", "token": "t", "serverId": "s", "userId": "u",
        "deviceId": "d" });
    assert!(!unsafe { segno_start(component.bridge, text(&sign_in).as_ptr()) });
}

/// Reads from a real Segno, as a remote only, and changes nothing. `SEGNO_BRIDGE_SIGN_IN` is the JSON that
/// `segno_start` takes, with `installId`.
#[test]
#[ignore = "needs a test server"]
fn a_real_segno_can_be_read() {
    let sign_in: Value = serde_json::from_str(&std::env::var("SEGNO_BRIDGE_SIGN_IN").unwrap()).unwrap();
    let component = Component::with("real", &sign_in["installId"]);
    // SAFETY: from `segno_open`.
    let bridge = unsafe { &*component.bridge };
    assert!(bridge.start(serde_json::from_value(sign_in).unwrap(), false));
    let live = component.update("live");
    assert!(live["playOn"].is_array() && component.update("colour")["palette"]["raw"].is_string());

    let mut covers = Vec::new();
    for order in ["added", "released", "bestNew", "played", "title"] {
        let start = component.asks(&json!({ "ask": "albumsStart", "order": order }));
        let whole = component.asks(&json!({ "ask": "albums", "order": order }));
        let (some, all) = (start["albums"].as_array().unwrap(), whole["albums"].as_array().unwrap());
        let headings = whole["headings"].as_array().unwrap();
        assert!(some.len() <= all.len() && headings.is_empty() == all.is_empty(), "{order}");
        covers
            .extend(some.iter().map(|album| album["cover"].clone()).filter(|cover| !cover.is_null()).take(5));
    }
    let album =
        component.asks(&json!({ "ask": "firstAlbums", "order": "title", "count": 1 }))["albums"][0].clone();
    let page = component.asks(&json!({ "ask": "album", "id": album["id"] }));
    assert_eq!(page["songs"].as_array().unwrap().len() as u64, number(&page["album"]["songCount"]));
    let artist = component.asks(&json!({ "ask": "artists" }))[0].clone();
    let artist = component.asks(&json!({ "ask": "artist", "id": artist["id"] }));
    assert!(artist["albums"].is_array());
    for playlist in component.asks(&json!({ "ask": "playlists" })).as_array().unwrap().iter().take(3) {
        assert!(component.asks(&json!({ "ask": "playlist", "id": playlist["id"] }))["songs"].is_array());
    }
    let found = component.asks(&json!({ "ask": "search", "text": album["name"] }));
    assert!(number(&found["total"]["albums"]) > 0);
    assert!(!component.asks(&json!({ "ask": "server" }))["version"].as_str().unwrap().is_empty());
    assert!(component.asks(&json!({ "ask": "stations" })).is_array());
    assert!(!covers.is_empty());
    for cover in covers {
        assert!(component.request(2, &json!({ "ask": "cover", "cover": cover, "pixels": 300 })));
        assert!(component.answer().3.is_some_and(|bytes| bytes.len() > 100));
    }
    assert!(component.close() && component.player.try_recv().is_err());
}
