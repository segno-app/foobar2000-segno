//! The core while somebody is signed in, with foobar2000 as its player.

use std::{
    io,
    panic::{AssertUnwindSafe, catch_unwind},
    path::Path,
    sync::{Arc, Mutex},
    thread,
    time::Instant,
};

use segno_client::{
    client::{Account, Client, Tell},
    clock::{Clock, SystemClock},
    device::Device,
    http::Http,
    player::{Command, Event, Item, Media, Player, Reason, StartId, Why},
    secret::Secret,
};
use serde::{Deserialize, Serialize};

use crate::host::{Callbacks, Gate, lock};

/// What a sign-in gives and a start takes.
#[derive(Serialize, Deserialize)]
#[serde(rename_all = "camelCase")]
pub struct SignIn {
    pub address: String,
    pub token: String,
    pub server_id: String,
    #[serde(default)]
    pub server_name: String,
    pub user_id: String,
    #[serde(default)]
    pub user_name: String,
    pub device_id: String,
}

/// The core counts its starts from 1 in every session. The component gets numbers that no other session has, so a
/// late event of an old one is none of the new one.
const STARTS: u64 = 1 << 32;
/// Of other songs than the one that plays: the next one, and some that foobar2000 may still have open.
const KEPT: usize = 16;

/// The songs that foobar2000 may open: the last ones, and every start of the song that plays. After a pause the core
/// gives it a new start, but foobar2000 goes on in the file that it opened for an older one.
#[derive(Default)]
struct Songs {
    /// The newest last.
    starts: Vec<(u64, Arc<dyn Media>)>,
    playing: u64,
}

impl Songs {
    fn get(&self, start: u64) -> Option<&Arc<dyn Media>> {
        self.starts.iter().find(|(known, _)| *known == start).map(|(_, media)| media)
    }

    fn add(&mut self, start: u64, media: Arc<dyn Media>) {
        self.starts.push((start, media));
        let playing = self.get(self.playing).cloned();
        let plays = playing.as_ref().and_then(|media| media.song());
        let stays = |(start, media): &(u64, Arc<dyn Media>)| {
            *start == self.playing || (plays.is_some() && media.song() == plays)
        };
        let others = self.starts.iter().filter(|one| !stays(one)).count();
        let mut too_many = others.saturating_sub(KEPT);
        self.starts.retain(|one| {
            let goes = too_many > 0 && !stays(one);
            too_many -= usize::from(goes);
            !goes
        });
    }
}

struct Foobar {
    callbacks: Callbacks,
    gate: Arc<Gate>,
    songs: Arc<Mutex<Songs>>,
    first: u64,
}

/// A command as the header describes it.
#[derive(Serialize)]
#[serde(tag = "do", rename_all = "camelCase", rename_all_fields = "camelCase")]
enum Do {
    Load { current: Song, next: Option<Song>, ms: u64, fades_in: bool, why: &'static str },
    Next { next: Option<Song> },
    Seek { ms: u64 },
    Stop,
    FadeOut,
}

#[derive(Serialize)]
#[serde(rename_all = "camelCase")]
struct Song {
    start: u64,
    song_id: Option<String>,
    suffix: Option<String>,
    gain_db: f64,
}

impl Foobar {
    fn song(&self, item: Item) -> Song {
        let start = self.first + item.start.0;
        let song = Song {
            start,
            song_id: item.media.song().map(str::to_owned),
            suffix: item.media.suffix().map(str::to_owned),
            gain_db: item.gain_db,
        };
        lock(&self.songs).add(start, item.media);
        song
    }
}

impl Player for Foobar {
    fn send(&self, command: Command) {
        let command = match command {
            Command::Load { current, next, at_ms, fades_in, why } => {
                let current = self.song(current);
                lock(&self.songs).playing = current.start;
                let why = match why {
                    Why::Pressed => "pressed",
                    Why::PlayOn { .. } => "playOn",
                    Why::Asked { .. } => "asked",
                    Why::GoesOn => "goesOn",
                };
                Do::Load { current, next: next.map(|next| self.song(next)), ms: at_ms, fades_in, why }
            }
            Command::SetNext(next) => Do::Next { next: next.map(|next| self.song(next)) },
            Command::Seek { ms } => Do::Seek { ms },
            Command::Stop => Do::Stop,
            Command::FadeOut => Do::FadeOut,
            // The volume is foobar2000's own (FB-PLY-01).
            Command::Volume { .. } => return,
        };
        if let Ok(json) = serde_json::to_string(&command) {
            self.gate.through(|| self.callbacks.json(self.callbacks.player, &json));
        }
    }
}

/// Who is signed in, and the sessions before while a callback of theirs is still running.
#[derive(Default)]
pub struct Sessions {
    pub current: Option<Arc<Session>>,
    /// With the current one. `segno_close` waits for all of them.
    pub all: Vec<Arc<Session>>,
}

impl Sessions {
    pub fn add(&mut self, session: Arc<Session>) {
        self.all.push(session.clone());
        self.current = Some(session);
    }

    /// After a sign-out. By then another session may be the current one.
    pub fn remove(&mut self, session: &Arc<Session>, is_quiet: bool) {
        if self.current.as_ref().is_some_and(|current| Arc::ptr_eq(current, session)) {
            self.current = None;
        }
        self.all.retain(|one| !(is_quiet && Arc::ptr_eq(one, session)));
    }
}

pub struct Session {
    pub client: Client,
    /// With connections of its own, for the sign-out after the core has ended.
    pub http: Http,
    tell: Mutex<Option<Tell>>,
    songs: Arc<Mutex<Songs>>,
    first: u64,
    updates: Arc<Gate>,
    player: Arc<Gate>,
}

impl Session {
    /// `number` is another one for each session. Without `plays` this computer is a remote only.
    pub fn start(
        sign_in: SignIn,
        device: &Device,
        folder: &Path,
        callbacks: Callbacks,
        number: u64,
        plays: bool,
    ) -> io::Result<Self> {
        let http = Http::new(&sign_in.address, device).map_err(|_| io::ErrorKind::InvalidInput)?;
        let http = http.with_token(Secret::new(sign_in.token));
        let account = Account {
            folder: folder.into(),
            cache: folder.join("cache"),
            server_id: sign_in.server_id,
            user_id: sign_in.user_id,
        };
        let (songs, updates, player) =
            (Arc::<Mutex<Songs>>::default(), Arc::<Gate>::default(), Arc::<Gate>::default());
        let first = number * STARTS;
        let foobar = Foobar { callbacks, gate: player.clone(), songs: songs.clone(), first };
        let clock = Arc::new(SystemClock::default());
        let mut tell = None;
        let (client, mut told) = Client::start(http.clone(), account, clock.clone(), |events| {
            tell = Some(events);
            plays.then(|| Box::new(foobar) as Box<dyn Player>)
        })?;
        let runtime = tokio::runtime::Builder::new_current_thread().build()?;
        let (gate, own_device) = (updates.clone(), sign_in.device_id);
        let listen = move || {
            while let Some(update) = runtime.block_on(told.next()) {
                let json = || crate::data::update(&update, &own_device, clock.steady());
                // A mistake costs this update only.
                if let Ok(Some(json)) = catch_unwind(AssertUnwindSafe(json)) {
                    gate.through(|| callbacks.json(callbacks.update, &json));
                }
            }
        };
        thread::Builder::new().name("segno-updates".into()).spawn(listen)?;
        Ok(Self { client, http, tell: Mutex::new(tell), songs, first, updates, player })
    }

    pub fn song(&self, start: u64) -> Option<Arc<dyn Media>> {
        lock(&self.songs).get(start).cloned()
    }

    /// `false`: not a start of this session, or an unknown kind.
    pub fn player_event(&self, kind: i32, start: u64, value: u64) -> bool {
        let of_core = |start: u64| {
            start.checked_sub(self.first).filter(|start| (1..STARTS).contains(start)).map(StartId)
        };
        let failed = |start, reason| Event::Failed { start, ms: value, reason };
        let event = match (kind, of_core(start)) {
            (0, Some(start)) => Event::Sounding(start),
            (1, Some(start)) => Event::Place { start, ms: value },
            (2, Some(start)) => Event::Waiting(start),
            (3, None) if start == 0 => Event::NextIs(None),
            (3, Some(start)) => Event::NextIs(Some(start)),
            (4, Some(from)) => match of_core(value) {
                Some(to) => {
                    lock(&self.songs).playing = value;
                    Event::Advanced { from, to }
                }
                None => return false,
            },
            (5, Some(start)) => Event::Ended(start),
            (6, Some(start)) => failed(start, Reason::Unplayable),
            (7, Some(start)) => failed(start, Reason::Broken),
            (8, Some(start)) => failed(start, Reason::NoOutput),
            (9, Some(start)) => Event::Busy(start),
            _ => return false,
        };
        lock(&self.tell).as_ref().map(|tell| tell(event)).is_some()
    }

    /// Ends the core. Segno gets the last place when it answers until then. No callback begins after this, and the
    /// answer says whether none is still inside. A second call waits for the same end.
    pub fn stop(&self, until: Instant) -> bool {
        self.updates.shut();
        if !self.client.quit(until.saturating_duration_since(Instant::now())) {
            tracing::warn!("the core did not end in time");
        }
        self.player.shut();
        self.updates.wait(until) & self.player.wait(until)
    }
}
