//! Requests with an answer: signing in and out, and what pages read. Each one is answered exactly once.

use std::{
    collections::HashMap,
    io,
    pin::Pin,
    sync::{Arc, Mutex, mpsc as blocking},
    thread,
    time::{Duration, Instant},
};

use segno_client::{
    api, device,
    http::{self, Http},
    library::{self, Library, LocalClock},
    secret::Secret,
    session::{self, SignInError, SignedOut},
};
use serde::{Deserialize, Serialize};
use tokio::{
    sync::{mpsc, oneshot},
    task::JoinSet,
};

use crate::{
    data::{self, Cover, all},
    host::{Callbacks, Gate, lock},
    session::{Session, Sessions, SignIn},
    zone,
};

/// Signing out waits this long for the core to give the music back.
const LONGEST_STOP: Duration = Duration::from_secs(2);

/// `segno_status` of the header, without `segno_ok`.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
#[repr(i32)]
pub enum Failure {
    Cancelled = 1,
    NoAnswer = 2,
    Gone = 3,
    Failed = 4,
    BadAddress = 5,
    NotSegno = 6,
    WrongCredentials = 7,
    TooManyAttempts = 8,
}

impl From<library::ReadError> for Failure {
    fn from(error: library::ReadError) -> Self {
        match error {
            library::ReadError::NoAnswer => Self::NoAnswer,
            library::ReadError::Gone => Self::Gone,
            library::ReadError::Failed => Self::Failed,
        }
    }
}

impl From<SignInError> for Failure {
    fn from(error: SignInError) -> Self {
        // Its text holds no address and no password.
        tracing::warn!(%error, "signing in");
        match error {
            SignInError::Address => Self::BadAddress,
            SignInError::Credentials => Self::WrongCredentials,
            SignInError::TooManyAttempts => Self::TooManyAttempts,
            SignInError::NotSegno => Self::NotSegno,
            SignInError::Failed(
                http::Error::NoAnswer(_) | http::Error::Refused { code: http::Code::Unavailable, .. },
            ) => Self::NoAnswer,
            SignInError::Failed(_) => Self::Failed,
        }
    }
}

pub enum Reply {
    Json(String),
    Bytes(Vec<u8>),
}

type Outcome = Result<Reply, Failure>;

fn json(value: &impl Serialize) -> Outcome {
    serde_json::to_string(value).map(Reply::Json).map_err(|_| Failure::Failed)
}

#[derive(Clone, Copy, Deserialize)]
#[serde(rename_all = "camelCase")]
pub enum Order {
    Added,
    Released,
    BestNew,
    Played,
    Title,
}

impl From<Order> for library::AlbumOrder {
    fn from(order: Order) -> Self {
        match order {
            Order::Added => Self::Added,
            Order::Released => Self::Released,
            Order::BestNew => Self::BestNew,
            Order::Played => Self::Played,
            Order::Title => Self::Title,
        }
    }
}

#[derive(Clone, Copy, Deserialize)]
#[serde(rename_all = "camelCase")]
pub enum FoundKind {
    Artists,
    Albums,
    Songs,
}

impl From<FoundKind> for library::FoundKind {
    fn from(kind: FoundKind) -> Self {
        match kind {
            FoundKind::Artists => Self::Artists,
            FoundKind::Albums => Self::Albums,
            FoundKind::Songs => Self::Songs,
        }
    }
}

#[derive(Deserialize)]
#[serde(tag = "ask", rename_all = "camelCase", rename_all_fields = "camelCase", deny_unknown_fields)]
pub enum Request {
    SignIn {
        address: String,
        user: String,
        password: String,
    },
    // With braces, serde refuses unknown members here too.
    SignOut {},
    /// For a sign-in that was given up while it was on its way.
    Revoke {
        address: String,
        token: String,
    },
    AlbumsStart {
        order: Order,
    },
    Albums {
        order: Order,
    },
    FirstAlbums {
        order: Order,
        count: usize,
    },
    ArtistsStart {},
    Artists {},
    /// Those of the albums started last.
    RecentArtists {
        count: usize,
    },
    Playlists {},
    Album {
        id: String,
    },
    Artist {
        id: String,
    },
    Playlist {
        id: String,
    },
    Search {
        text: String,
    },
    SearchMore {
        text: String,
        kind: FoundKind,
        offset: usize,
        count: usize,
    },
    Stations {},
    UndoDislike {
        station_id: String,
        album_id: String,
    },
    SaveQueue {
        name: String,
        queue_id: String,
    },
    DeletePlaylist {
        id: String,
        version: u64,
    },
    /// Name and version of the server, for About.
    Server {},
    Cover {
        cover: Cover,
        pixels: u32,
        /// Its file turned out to be damaged.
        #[serde(default)]
        again: bool,
    },
}

#[derive(Clone, Copy, PartialEq, Eq)]
enum Kind {
    SignIn,
    /// Not cancelled by the component: a token that nobody has any more must not stay valid (REQ-SES-03).
    SignOut,
    /// Ends with the session.
    Read,
}

impl Request {
    fn kind(&self) -> Kind {
        match self {
            Self::SignIn { .. } => Kind::SignIn,
            Self::SignOut {} | Self::Revoke { .. } => Kind::SignOut,
            _ => Kind::Read,
        }
    }

    async fn carry_out(
        self,
        device: device::Device,
        sessions: Arc<Mutex<Sessions>>,
        requests: Arc<Requests>,
    ) -> Outcome {
        if let Self::SignIn { address, user, password } = self {
            return sign_in(&address, &user, Secret::new(password), &device).await;
        }
        if let Self::Revoke { address, token } = self {
            let http = Http::new(&address, &device).map_err(|_| Failure::BadAddress)?;
            return revoke(&http.with_token(Secret::new(token))).await;
        }
        let session = lock(&sessions).current.clone().ok_or(Failure::Cancelled)?;
        if let Self::SignOut {} = self {
            return sign_out(session, sessions, requests).await;
        }
        self.read(session.client.library()).await
    }

    async fn read(self, library: &Library) -> Outcome {
        match self {
            // Carried out above.
            Self::SignIn { .. } | Self::SignOut {} | Self::Revoke { .. } => Err(Failure::Failed),
            Self::AlbumsStart { order } => {
                let start = library.albums_start(order.into()).await?;
                albums(&start.items, start.total, order)
            }
            Self::Albums { order } => {
                let whole = library.albums(order.into()).await?;
                albums(&whole, Some(whole.len()), order)
            }
            Self::FirstAlbums { order, count } => {
                albums(&library.first_albums(order.into(), count).await?, None, order)
            }
            Self::ArtistsStart {} => {
                let start = library.artists_start().await?;
                json(&data::Artists::new(&start.items, start.total))
            }
            Self::Artists {} => {
                let whole = library.artists().await?;
                json(&data::Artists::new(&whole, Some(whole.len())))
            }
            Self::RecentArtists { count } => {
                json(&data::Artists::new(&library.recent_artists(count).await?, None))
            }
            Self::Playlists {} => {
                let playlists = library.playlists().await?;
                let playlists: Vec<data::Playlist> = playlists.iter().map(|one| (&**one).into()).collect();
                json(&playlists)
            }
            Self::Album { id } => json(&data::AlbumPage::from(&*library.album(&id).await?)),
            Self::Artist { id } => json(&data::ArtistPage::from(&*library.artist(&id).await?)),
            Self::Playlist { id } => json(&data::PlaylistPage::from(&*library.playlist(&id).await?)),
            Self::Search { text } => json(&data::Found::from(&library.search(&text).await?)),
            Self::SearchMore { text, kind, offset, count } => {
                json(&data::Found::from(&library.search_more(&text, kind.into(), offset, count).await?))
            }
            Self::Stations {} => json(&all::<_, data::Station>(&library.stations().await?)),
            Self::UndoDislike { station_id, album_id } => {
                library.undo_dislike(&station_id, &album_id).await?;
                json(&serde_json::json!({}))
            }
            Self::SaveQueue { name, queue_id } => {
                json(&data::Playlist::from(&library.save_queue(&name, &queue_id).await?))
            }
            Self::DeletePlaylist { id, version } => {
                json(&serde_json::json!({ "deleted": library.delete_playlist(&id, version).await? }))
            }
            Self::Server {} => {
                let software = library.software().await?;
                json(&serde_json::json!({ "name": software.name, "version": software.version }))
            }
            Self::Cover { cover, pixels, again } => {
                let cover = cover.into();
                let reading =
                    if again { library.cover_again(&cover, pixels) } else { library.cover(&cover, pixels) };
                let file = reading.await?;
                let read = tokio::task::spawn_blocking(move || std::fs::read(file)).await;
                read.ok().and_then(Result::ok).map(Reply::Bytes).ok_or(Failure::Failed)
            }
        }
    }
}

fn albums(albums: &[Arc<api::Album>], total: Option<usize>, order: Order) -> Outcome {
    json(&data::Albums::new(albums, total, order.into(), &LocalClock::now(&zone::offset)))
}

async fn sign_in(address: &str, user: &str, password: Secret, device: &device::Device) -> Outcome {
    let session = session::sign_in(address, user, &password, device).await?;
    json(&SignIn {
        address: session.address,
        token: session.token.reveal().into(),
        server_id: session.server_id,
        server_name: session.server_name,
        user_id: session.user_id,
        user_name: session.user_name,
        device_id: session.device_id,
    })
}

/// Also when Segno has refused the token before: then it counts as revoked (REQ-SES-03).
async fn revoke(http: &Http) -> Outcome {
    json(&serde_json::json!({ "revoked": session::sign_out(http).await == SignedOut::Revoked }))
}

async fn sign_out(session: Arc<Session>, sessions: Arc<Mutex<Sessions>>, requests: Arc<Requests>) -> Outcome {
    requests.cancel_reads();
    let ending = session.clone();
    // It goes on to its end also when `segno_close` ends this request.
    let stopped = tokio::task::spawn_blocking(move || {
        let is_quiet = ending.stop(Instant::now() + LONGEST_STOP);
        lock(&sessions).remove(&ending, is_quiet);
    });
    let _ = stopped.await;
    revoke(&session.http).await
}

type Job = Pin<Box<dyn Future<Output = ()> + Send>>;

struct Entry {
    /// Dropped to cancel it.
    cancel: Option<oneshot::Sender<()>>,
    kind: Kind,
}

#[derive(Default)]
struct Pending {
    /// `None` after the end.
    jobs: Option<mpsc::UnboundedSender<Job>>,
    entries: HashMap<u64, Entry>,
}

/// The requests without an answer yet. The answers come on one thread.
pub struct Requests {
    pending: Mutex<Pending>,
    callbacks: Callbacks,
    gate: Gate,
    /// Disconnected when the last answer was given.
    ended: Mutex<blocking::Receiver<()>>,
}

impl Requests {
    pub fn new(callbacks: Callbacks) -> io::Result<Arc<Self>> {
        let runtime =
            tokio::runtime::Builder::new_current_thread().enable_all().max_blocking_threads(4).build()?;
        let (jobs, mut incoming) = mpsc::unbounded_channel::<Job>();
        let (ending, ended) = blocking::channel::<()>();
        let work = move || {
            runtime.block_on(async {
                let mut running = JoinSet::new();
                loop {
                    tokio::select! {
                        job = incoming.recv() => match job {
                            Some(job) => _ = running.spawn(job),
                            None => break,
                        },
                        Some(_) = running.join_next() => {}
                    }
                }
                while running.join_next().await.is_some() {}
            });
            drop(ending);
            // Neither a slow disk nor a sign-out holds up the end.
            runtime.shutdown_background();
        };
        thread::Builder::new().name("segno-answers".into()).spawn(work)?;
        Ok(Arc::new(Self {
            pending: Mutex::new(Pending { jobs: Some(jobs), entries: HashMap::new() }),
            callbacks,
            gate: Gate::default(),
            ended: Mutex::new(ended),
        }))
    }

    /// `false`: the number is in use, or this has ended. Then no answer comes.
    pub fn add(
        self: &Arc<Self>,
        number: u64,
        request: Request,
        device: device::Device,
        sessions: Arc<Mutex<Sessions>>,
    ) -> bool {
        let (cancel, cancelled) = oneshot::channel::<()>();
        let mut pending = lock(&self.pending);
        if pending.entries.contains_key(&number) {
            return false;
        }
        let Some(jobs) = pending.jobs.clone() else { return false };
        let entry = Entry { cancel: Some(cancel), kind: request.kind() };
        let requests = self.clone();
        let job = async move {
            // A task of its own, so that a panic in it is an answer too.
            let mut work = tokio::spawn(request.carry_out(device, sessions, requests.clone()));
            let outcome = tokio::select! {
                biased;
                _ = cancelled => {
                    work.abort();
                    Err(Failure::Cancelled)
                }
                outcome = &mut work => outcome.unwrap_or(Err(Failure::Failed)),
            };
            requests.answer(number, outcome);
        };
        let taken = jobs.send(Box::pin(job)).is_ok();
        if taken {
            pending.entries.insert(number, entry);
        }
        taken
    }

    fn answer(&self, number: u64, outcome: Outcome) {
        let entry = lock(&self.pending).entries.remove(&number);
        // Cancelled in the last moment: `cancel` has said so.
        let is_cancelled = entry.is_none_or(|entry| entry.cancel.is_none());
        self.gate.through(|| match outcome {
            _ if is_cancelled => self.callbacks.answer(number, Failure::Cancelled as i32, None, None),
            Ok(Reply::Json(json)) => self.callbacks.answer(number, 0, Some(&json), None),
            Ok(Reply::Bytes(bytes)) => self.callbacks.answer(number, 0, None, Some(&bytes)),
            Err(failure) => self.callbacks.answer(number, failure as i32, None, None),
        });
    }

    /// Whether it was still without an answer and can be cancelled. Then the answer is `Cancelled`.
    pub fn cancel(&self, number: u64) -> bool {
        let mut pending = lock(&self.pending);
        let entry = pending.entries.get_mut(&number).filter(|entry| entry.kind != Kind::SignOut);
        entry.is_some_and(|entry| entry.cancel.take().is_some())
    }

    /// Those that need the session, which ends.
    fn cancel_reads(&self) {
        let mut pending = lock(&self.pending);
        pending
            .entries
            .values_mut()
            .filter(|entry| entry.kind == Kind::Read)
            .for_each(|entry| entry.cancel = None);
    }

    /// Cancels all and takes no more.
    pub fn end(&self) {
        let mut pending = lock(&self.pending);
        pending.jobs = None;
        pending.entries.values_mut().for_each(|entry| entry.cancel = None);
    }

    pub fn has_ended(&self) -> bool {
        lock(&self.pending).jobs.is_none()
    }

    /// After `end`: whether every answer was given until then. After this none begins.
    pub fn wait(&self, until: Instant) -> bool {
        let longest = until.saturating_duration_since(Instant::now());
        let _ = lock(&self.ended).recv_timeout(longest);
        self.gate.shut();
        self.gate.wait(until)
    }
}
