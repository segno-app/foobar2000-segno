//! The core's data as the JSON of `include/segno_bridge.h`: the core's own types can only be read. Colours are
//! 0xRRGGBB, times are milliseconds since 1970.

use std::sync::Arc;

use segno_client::{
    api::{self, Rgb},
    blocks,
    client::Update as Told,
    colour,
    http::Code,
    library,
    machine::{Steady, lane::Notice as Said, link, list::GainSource, live::Anchor},
    player::Reason,
};
use serde::{Deserialize, Serialize};

/// So many whole covers fit into a row of the menu of queues, as in the desktop apps (REQ-QUE-05).
const COVERS_IN_ROW: usize = 5;

fn number(Rgb(r, g, b): Rgb) -> u32 {
    u32::from_be_bytes([0, r, g, b])
}

fn rgb(number: u32) -> Rgb {
    let [_, r, g, b] = number.to_be_bytes();
    Rgb(r, g, b)
}

#[derive(Debug, Clone, PartialEq, Serialize, Deserialize)]
#[serde(deny_unknown_fields)]
pub struct Cover {
    pub id: String,
    /// A playlist's picture that Segno drew, with a transparent ground.
    #[serde(default)]
    pub generated: bool,
}

impl From<&api::Cover> for Cover {
    fn from(cover: &api::Cover) -> Self {
        Self { id: cover.id.clone(), generated: cover.generated }
    }
}

impl From<Cover> for api::Cover {
    fn from(cover: Cover) -> Self {
        Self { id: cover.id, generated: cover.generated }
    }
}

#[derive(Debug, Clone, Copy, Serialize, Deserialize)]
#[serde(rename_all = "camelCase", deny_unknown_fields)]
pub struct Palette {
    raw: u32,
    text: u32,
    on_accent: u32,
    backdrop: u32,
    /// Of the backdrop.
    strength: f64,
}

impl From<api::Palette> for Palette {
    fn from(palette: api::Palette) -> Self {
        Self {
            raw: number(palette.raw),
            text: number(palette.text),
            on_accent: number(palette.on_accent),
            backdrop: number(palette.backdrop.color),
            strength: palette.backdrop.strength,
        }
    }
}

impl From<Palette> for api::Palette {
    fn from(palette: Palette) -> Self {
        Self {
            raw: rgb(palette.raw),
            text: rgb(palette.text),
            on_accent: rgb(palette.on_accent),
            backdrop: api::Glow { color: rgb(palette.backdrop), strength: palette.strength },
        }
    }
}

/// `null` for nothing.
fn cover(cover: &Option<api::Cover>) -> Option<Cover> {
    cover.as_ref().map(Into::into)
}

pub fn all<'a, T: 'a, R: From<&'a T>>(items: &'a [T]) -> Vec<R> {
    items.iter().map(R::from).collect()
}

/// A part of an artist credit. With an id it is a link.
#[derive(Serialize)]
#[serde(rename_all = "camelCase")]
struct Credit<'a> {
    text: &'a str,
    artist_id: Option<&'a str>,
}

impl<'a> From<&'a api::Credit> for Credit<'a> {
    fn from(credit: &'a api::Credit) -> Self {
        Self { text: &credit.text, artist_id: credit.artist_id.as_deref() }
    }
}

#[derive(Serialize)]
struct Named<'a> {
    id: &'a str,
    name: &'a str,
}

#[derive(Serialize)]
#[serde(rename_all = "camelCase")]
struct Disc<'a> {
    disc: u32,
    title: Option<&'a str>,
    duration_ms: u64,
}

/// A device that wrote something, as it was called then.
#[derive(Serialize)]
#[serde(rename_all = "camelCase")]
struct Writer<'a> {
    device_id: &'a str,
    device_name: &'a str,
    kind: Option<&'static str>,
}

impl<'a> From<&'a api::Writer> for Writer<'a> {
    fn from(writer: &'a api::Writer) -> Self {
        Self {
            device_id: &writer.device_id,
            device_name: &writer.device_name,
            kind: writer.kind.map(kind_name),
        }
    }
}

fn kind_name(kind: api::Kind) -> &'static str {
    match kind {
        api::Kind::Phone => "phone",
        api::Kind::Tablet => "tablet",
        api::Kind::Laptop => "laptop",
        api::Kind::Desktop => "desktop",
        api::Kind::Car => "car",
        api::Kind::Web => "web",
        api::Kind::Other => "other",
    }
}

/// Where the user left an album (§8).
#[derive(Serialize)]
#[serde(rename_all = "camelCase")]
struct ResumePoint<'a> {
    song_id: &'a str,
    index: usize,
    ms: u64,
    song_duration_ms: u64,
    at: Option<u64>,
    by: Option<Writer<'a>>,
}

#[derive(Serialize)]
#[serde(rename_all = "camelCase")]
pub struct Album<'a> {
    id: &'a str,
    name: &'a str,
    artist_name: &'a str,
    credit: Vec<Credit<'a>>,
    artists: Vec<Named<'a>>,
    is_compilation: bool,
    year: Option<i32>,
    original_year: Option<i32>,
    release_types: &'a [String],
    genres: &'a [String],
    record_label: Option<&'a str>,
    catalog_number: Option<&'a str>,
    edition_title: Option<&'a str>,
    edition_year: Option<i32>,
    media: Option<&'a str>,
    audio_format: Option<&'a str>,
    song_count: usize,
    duration_ms: u64,
    discs: Vec<Disc<'a>>,
    cover: Option<Cover>,
    accent: Option<Palette>,
    created_at: Option<u64>,
    rating: u8,
    play_count: u32,
    last_listened_at: Option<u64>,
    progress: Option<&'static str>,
    resume: Option<ResumePoint<'a>>,
    section: &'static str,
}

impl<'a> From<&'a Arc<api::Album>> for Album<'a> {
    fn from(album: &'a Arc<api::Album>) -> Self {
        let edition = album.edition.as_ref();
        Self {
            id: &album.id,
            name: &album.name,
            artist_name: &album.artist_name,
            credit: all(&album.credit),
            artists: album
                .artists
                .iter()
                .map(|artist| Named { id: &artist.id, name: &artist.name })
                .collect(),
            is_compilation: album.is_compilation,
            year: album.release_date.map(|date| date.year).or(album.year),
            original_year: album.original_release_date.map(|date| date.year),
            release_types: &album.release_types,
            genres: &album.genres,
            record_label: album.record_label.as_deref(),
            catalog_number: album.catalog_number.as_deref(),
            edition_title: edition.and_then(|edition| edition.title.as_deref()),
            edition_year: edition.and_then(|edition| edition.year),
            media: album.media.as_deref(),
            audio_format: album.audio_format.as_deref(),
            song_count: album.song_count,
            duration_ms: album.duration_ms,
            discs: album
                .discs
                .iter()
                .map(|disc| Disc {
                    disc: disc.disc,
                    title: disc.title.as_deref(),
                    duration_ms: disc.duration_ms,
                })
                .collect(),
            cover: cover(&album.cover),
            accent: album.accent.map(Into::into),
            created_at: album.created_at.map(|time| time.0),
            rating: album.user_rating,
            play_count: album.play_count,
            last_listened_at: album.last_listened_at.map(|time| time.0),
            progress: album.progress.map(|progress| match progress {
                api::Progress::Playing => "playing",
                api::Progress::Unfinished => "unfinished",
                api::Progress::Finished => "finished",
                api::Progress::Other => "other",
            }),
            resume: album.resume.as_ref().map(|point| ResumePoint {
                song_id: &point.song_id,
                index: point.index,
                ms: point.position_ms,
                song_duration_ms: point.song_duration_ms,
                at: point.updated_at.map(|time| time.0),
                by: point.updated_by.as_ref().map(Into::into),
            }),
            section: match library::Section::of(album) {
                library::Section::Albums => "albums",
                library::Section::Eps => "eps",
                library::Section::Singles => "singles",
                library::Section::Live => "live",
                library::Section::Compilations => "compilations",
                library::Section::Soundtracks => "soundtracks",
                library::Section::Remixes => "remixes",
                library::Section::Demos => "demos",
                library::Section::Bootlegs => "bootlegs",
                library::Section::Interviews => "interviews",
                library::Section::AppearsOn => "appearsOn",
            },
        }
    }
}

/// What an album stands under in a sorted list (REQ-BRW-03).
#[derive(Debug, PartialEq, Serialize)]
#[serde(tag = "kind", rename_all = "camelCase")]
enum Heading {
    Letter { letter: String },
    Year { year: Option<i32> },
    Today,
    Yesterday,
    ThisWeek,
    EarlierInMonth { month: u8 },
    Month { month: u8 },
    UnknownDate,
}

impl From<library::Heading> for Heading {
    fn from(heading: library::Heading) -> Self {
        match heading {
            library::Heading::Letter(letter) => Self::Letter { letter },
            library::Heading::Year(year) => Self::Year { year },
            library::Heading::Today => Self::Today,
            library::Heading::Yesterday => Self::Yesterday,
            library::Heading::ThisWeek => Self::ThisWeek,
            library::Heading::EarlierInMonth(month) => Self::EarlierInMonth { month },
            library::Heading::Month(month) => Self::Month { month },
            library::Heading::UnknownDate => Self::UnknownDate,
        }
    }
}

/// Some albums that follow each other under one heading.
#[derive(Serialize)]
struct Group {
    start: usize,
    #[serde(flatten)]
    heading: Heading,
}

/// A long list, or its beginning. `total` is of the whole list, `null` when Segno does not say it.
#[derive(Serialize)]
pub struct Albums<'a> {
    albums: Vec<Album<'a>>,
    headings: Vec<Group>,
    total: Option<usize>,
}

impl<'a> Albums<'a> {
    pub fn new(
        albums: &'a [Arc<api::Album>],
        total: Option<usize>,
        order: library::AlbumOrder,
        clock: &library::LocalClock,
    ) -> Self {
        let mut headings: Vec<Group> = Vec::new();
        for (start, album) in albums.iter().enumerate() {
            let heading = order.heading(album, clock).into();
            if headings.last().is_none_or(|last| last.heading != heading) {
                headings.push(Group { start, heading });
            }
        }
        Self { albums: all(albums), headings, total }
    }
}

#[derive(Serialize)]
#[serde(rename_all = "camelCase")]
pub struct Artist<'a> {
    id: &'a str,
    name: &'a str,
    sort_name: &'a str,
    letter: &'a str,
    genres: &'a [String],
    album_count: usize,
    release_count: usize,
    song_count: usize,
    cover: Option<Cover>,
    accent: Option<Palette>,
    mean_rating: Option<f64>,
    play_count: u32,
    last_played_at: Option<u64>,
}

impl<'a> From<&'a Arc<api::Artist>> for Artist<'a> {
    fn from(artist: &'a Arc<api::Artist>) -> Self {
        Self {
            id: &artist.id,
            name: &artist.name,
            sort_name: &artist.sort_name,
            letter: &artist.letter,
            genres: &artist.genres,
            album_count: artist.album_count,
            release_count: artist.release_count,
            song_count: artist.song_count,
            cover: cover(&artist.cover),
            accent: artist.accent.map(Into::into),
            mean_rating: artist.mean_rating,
            play_count: artist.play_count,
            last_played_at: artist.last_played_at.map(|time| time.0),
        }
    }
}

#[derive(Serialize)]
pub struct Artists<'a> {
    artists: Vec<Artist<'a>>,
    total: Option<usize>,
}

impl<'a> Artists<'a> {
    pub fn new(artists: &'a [Arc<api::Artist>], total: Option<usize>) -> Self {
        Self { artists: all(artists), total }
    }
}

#[derive(Serialize)]
#[serde(rename_all = "camelCase")]
pub struct Playlist<'a> {
    id: &'a str,
    name: &'a str,
    comment: Option<&'a str>,
    song_count: usize,
    duration_ms: u64,
    cover: Option<Cover>,
    accent: Option<Palette>,
    owner: Option<Named<'a>>,
    read_only: bool,
    version: u64,
    updated_at: Option<u64>,
    mosaic: Vec<Cover>,
}

impl<'a> From<&'a api::Playlist> for Playlist<'a> {
    fn from(playlist: &'a api::Playlist) -> Self {
        Self {
            id: &playlist.id,
            name: &playlist.name,
            comment: playlist.comment.as_deref(),
            song_count: playlist.song_count,
            duration_ms: playlist.duration_ms,
            cover: cover(&playlist.cover),
            accent: playlist.accent.map(Into::into),
            owner: playlist.owner.as_ref().map(|owner| Named { id: &owner.id, name: &owner.name }),
            read_only: playlist.read_only,
            version: playlist.version,
            updated_at: playlist.updated_at.map(|time| time.0),
            mosaic: all(playlist.mosaic.as_deref().unwrap_or_default()),
        }
    }
}

#[derive(Serialize)]
#[serde(rename_all = "camelCase")]
pub struct Song<'a> {
    id: &'a str,
    title: &'a str,
    album_id: Option<&'a str>,
    album_name: &'a str,
    artist_name: &'a str,
    album_artist_name: &'a str,
    credit: Vec<Credit<'a>>,
    track: Option<u32>,
    disc: Option<u32>,
    disc_subtitle: Option<&'a str>,
    year: Option<i32>,
    duration_ms: u64,
    cover: Option<Cover>,
    suffix: Option<&'a str>,
}

impl<'a> From<&'a Arc<api::Song>> for Song<'a> {
    fn from(song: &'a Arc<api::Song>) -> Self {
        Self {
            id: &song.id,
            title: &song.title,
            album_id: song.album_id.as_deref(),
            album_name: &song.album_name,
            artist_name: &song.artist_name,
            album_artist_name: &song.album_artist_name,
            credit: all(&song.credit),
            track: song.track,
            disc: song.disc,
            disc_subtitle: song.disc_subtitle.as_deref(),
            year: song.year,
            duration_ms: song.duration_ms,
            cover: cover(&song.cover),
            suffix: song.file.suffix.as_deref(),
        }
    }
}

#[derive(Serialize)]
pub struct AlbumPage<'a> {
    album: Album<'a>,
    songs: Vec<Song<'a>>,
}

impl<'a> From<&'a library::AlbumPage> for AlbumPage<'a> {
    fn from(page: &'a library::AlbumPage) -> Self {
        Self { album: (&page.album).into(), songs: all(&page.songs) }
    }
}

#[derive(Serialize)]
pub struct ArtistPage<'a> {
    artist: Artist<'a>,
    albums: Vec<Album<'a>>,
}

impl<'a> From<&'a library::ArtistPage> for ArtistPage<'a> {
    fn from(page: &'a library::ArtistPage) -> Self {
        Self { artist: (&page.artist).into(), albums: all(&page.albums) }
    }
}

#[derive(Serialize)]
pub struct PlaylistPage<'a> {
    playlist: Playlist<'a>,
    songs: Vec<Song<'a>>,
}

impl<'a> From<&'a library::PlaylistPage> for PlaylistPage<'a> {
    fn from(page: &'a library::PlaylistPage) -> Self {
        Self { playlist: (&*page.playlist).into(), songs: all(&page.songs) }
    }
}

#[derive(Serialize)]
#[serde(rename_all = "camelCase")]
pub struct Found<'a> {
    artists: Vec<Artist<'a>>,
    albums: Vec<Album<'a>>,
    songs: Vec<Song<'a>>,
    artists_total: usize,
    albums_total: usize,
    songs_total: usize,
    best: Option<&'static str>,
}

impl<'a> From<&'a library::Found> for Found<'a> {
    fn from(found: &'a library::Found) -> Self {
        Self {
            artists: all(&found.artists),
            albums: all(&found.albums),
            songs: all(&found.songs),
            artists_total: found.total.artists,
            albums_total: found.total.albums,
            songs_total: found.total.songs,
            best: found.best.map(|kind| match kind {
                library::FoundKind::Artists => "artists",
                library::FoundKind::Albums => "albums",
                library::FoundKind::Songs => "songs",
            }),
        }
    }
}

/// A DJ, in Segno's words (§10.1).
#[derive(Serialize)]
#[serde(rename_all = "camelCase")]
pub struct Station<'a> {
    id: &'a str,
    name: &'a str,
    summary: &'a str,
    description: &'a str,
    icon: &'a str,
    album_count: usize,
}

impl<'a> From<&'a library::Station> for Station<'a> {
    fn from(station: &'a library::Station) -> Self {
        Self {
            id: &station.id,
            name: &station.name,
            summary: &station.summary,
            description: &station.description,
            icon: &station.icon,
            album_count: station.album_count,
        }
    }
}

#[derive(Serialize)]
#[serde(rename_all = "camelCase")]
struct QueuedAlbum<'a> {
    title: &'a str,
    artist_name: &'a str,
    cover: Option<Cover>,
    song_count: usize,
}

/// An earlier queue (REQ-QUE-05).
#[derive(Serialize)]
#[serde(rename_all = "camelCase")]
pub struct EarlierQueue<'a> {
    id: &'a str,
    title: &'a str,
    song_count: usize,
    played_at: Option<u64>,
    played_by: Option<Writer<'a>>,
    finished: bool,
    albums: Vec<QueuedAlbum<'a>>,
    resume: usize,
    done: usize,
    shown_from: usize,
    shown_to: usize,
}

impl<'a> From<&'a library::EarlierQueue> for EarlierQueue<'a> {
    fn from(queue: &'a library::EarlierQueue) -> Self {
        let sight = queue.in_sight(COVERS_IN_ROW);
        let album = |album: &'a library::QueuedAlbum| QueuedAlbum {
            title: &album.title,
            artist_name: &album.artist_name,
            cover: cover(&album.cover),
            song_count: album.song_count,
        };
        Self {
            id: &queue.id,
            title: &queue.title,
            song_count: queue.song_count,
            played_at: queue.played_at.map(|time| time.0),
            played_by: queue.played_by.as_ref().map(Into::into),
            finished: queue.finished,
            albums: queue.albums.iter().map(album).collect(),
            resume: queue.resume,
            done: queue.done,
            shown_from: sight.start,
            shown_to: sight.end,
        }
    }
}

#[derive(Serialize)]
#[serde(rename_all = "camelCase")]
struct Now<'a> {
    song_id: &'a str,
    title: &'a str,
    artist_name: &'a str,
    artist_id: Option<&'a str>,
    album_id: Option<&'a str>,
    album_name: &'a str,
    year: Option<i32>,
    cover: Option<Cover>,
    duration_ms: u64,
    album_rating: u8,
}

/// Songs of one album that show as a block (REQ-QUE-02).
#[derive(Serialize)]
struct Block {
    start: usize,
    count: usize,
}

#[derive(Serialize)]
#[serde(rename_all = "camelCase")]
struct Queue<'a> {
    id: &'a str,
    name: &'a str,
    items: &'a [String],
    album_ids: &'a [Option<String>],
    blocks: Vec<Block>,
    current_index: usize,
    state: &'static str,
    finished: bool,
    shuffle: bool,
    repeat: &'static str,
    station: Option<&'a str>,
    playlist_id: Option<&'a str>,
    now: Option<Now<'a>>,
}

impl<'a> From<&'a api::Queue> for Queue<'a> {
    fn from(queue: &'a api::Queue) -> Self {
        let block = |part| match part {
            blocks::Part::Album(items) => Some(Block { start: items.start, count: items.len() }),
            blocks::Part::Song(_) => None,
        };
        let now = |now: &'a api::Now| Now {
            song_id: &now.song_id,
            title: &now.title,
            artist_name: &now.artist_name,
            artist_id: now.artist_id.as_deref(),
            album_id: now.album_id.as_deref(),
            album_name: &now.album_name,
            year: now.year,
            cover: cover(&now.cover),
            duration_ms: now.duration_ms,
            album_rating: now.album_rating,
        };
        Self {
            id: &queue.id,
            name: &queue.name,
            items: &queue.items,
            album_ids: &queue.album_ids,
            blocks: blocks::parts(&queue.album_ids).into_iter().filter_map(block).collect(),
            current_index: queue.current_index,
            state: match queue.state {
                api::QueueState::Playing => "playing",
                api::QueueState::Paused => "paused",
                api::QueueState::Stopped => "stopped",
            },
            finished: queue.finished,
            shuffle: queue.shuffle,
            repeat: match queue.repeat {
                api::Repeat::Off => "off",
                api::Repeat::All => "all",
                api::Repeat::One => "one",
            },
            station: queue.station.as_deref(),
            playlist_id: queue.playlist_id.as_deref(),
            now: queue.now.as_ref().map(now),
        }
    }
}

#[derive(Serialize)]
#[serde(rename_all = "camelCase")]
struct Device<'a> {
    id: &'a str,
    name: &'a str,
    app_name: &'a str,
    kind: &'static str,
    /// The music plays there.
    is_holder: bool,
}

impl<'a> From<&'a api::Device> for Device<'a> {
    fn from(device: &'a api::Device) -> Self {
        Self {
            id: &device.device_id,
            name: &device.device_name,
            app_name: &device.app_name,
            kind: kind_name(device.kind),
            is_holder: device.is_holder,
        }
    }
}

/// A place at this moment.
#[derive(Serialize)]
#[serde(rename_all = "camelCase")]
struct Place {
    ms: u64,
    running: bool,
    duration_ms: u64,
}

#[derive(Serialize)]
#[serde(rename_all = "camelCase")]
struct Here<'a> {
    index: usize,
    song_id: &'a str,
    playing: bool,
    #[serde(flatten)]
    place: Place,
    gain_db: Option<f64>,
    /// `album`, `song`, or `none` when Segno has no value.
    gain_of: Option<&'static str>,
}

#[derive(Serialize)]
#[serde(rename_all = "camelCase")]
struct Lost<'a> {
    device_id: &'a str,
    device_name: &'a str,
    kind: &'static str,
}

// Each one is written at once and goes nowhere.
#[allow(clippy::large_enum_variant)]
#[derive(Serialize)]
#[serde(tag = "type", rename_all = "camelCase", rename_all_fields = "camelCase")]
enum Update<'a> {
    Connection {
        state: &'static str,
    },
    Live {
        queue: Option<Queue<'a>>,
        /// The device that plays.
        holder: Option<Named<'a>>,
        /// The choices of Play On, in their order (REQ-CON-08).
        play_on: Vec<Device<'a>>,
        moving_to: Option<&'a str>,
        lost: Option<Lost<'a>>,
        next_station: Option<Named<'a>>,
        place: Option<Place>,
        here: Option<Here<'a>>,
        now_playing_album_id: Option<&'a str>,
        can_go_next: bool,
        can_go_back: bool,
    },
    Notice {
        notice: &'static str,
        /// A device, a title, a reason or an album id, see the header.
        about: Option<&'a str>,
        reason: Option<&'a str>,
    },
    ReadPageAgain,
    Songs {
        songs: Vec<Song<'a>>,
        missing: &'a [String],
    },
    Queues {
        queues: Vec<EarlierQueue<'a>>,
    },
    Colour {
        palette: Palette,
        cover: Option<Cover>,
    },
    Rated {
        album_id: &'a str,
        rating: u8,
    },
}

/// Why Segno refused a press.
fn refusal(code: &Code) -> &'static str {
    match code {
        Code::EmptyQueue => "emptyQueue",
        Code::EndOfQueue => "endOfQueue",
        Code::NothingToPlay => "nothingToPlay",
        Code::NoPlayer => "noPlayer",
        Code::DeviceOffline => "deviceOffline",
        Code::SingleRelease => "singleRelease",
        Code::NotFound => "notFound",
        Code::IndexMismatch | Code::VersionConflict | Code::UnknownItems => "queueChanged",
        Code::Unavailable => "notReady",
        _ => "other",
    }
}

fn notice(said: &Said) -> Update<'_> {
    let (notice, about, reason) = match said {
        Said::DidNotRespond { device } => ("didNotRespond", Some(device), None),
        Said::CouldNot { device, reason } => ("couldNot", Some(device), Some(reason.as_str())),
        Said::SegnoDidNotAnswer => ("noAnswer", None, None),
        Said::Refused(code) => ("refused", None, Some(refusal(code))),
        Said::QueueChanged => ("queueChanged", None, None),
        Said::NothingToPlay => ("nothingToPlay", None, None),
        Said::DidNotStart => ("didNotStart", None, None),
        Said::PlaybackFailed(Reason::Broken) => ("brokeOff", None, None),
        Said::PlaybackFailed(Reason::Unplayable) => ("unplayable", None, None),
        Said::PlaybackFailed(Reason::NoOutput) => ("noOutput", None, None),
        Said::Skipped { title } => ("skipped", Some(title), None),
        Said::Disliked { album_id } => ("disliked", Some(album_id), None),
        Said::NotRated => ("notRated", None, None),
        Said::Internal => ("internal", None, None),
    };
    Update::Notice { notice, about: about.map(String::as_str), reason }
}

/// An update as JSON. `None`: foobar2000 has a volume of its own, so the core's says nothing here.
pub fn update(told: &Told, own_device: &str, now: Steady) -> Option<String> {
    let place = |anchor: Anchor| Place {
        ms: anchor.position(now),
        running: anchor.running,
        duration_ms: anchor.duration_ms,
    };
    let update = match told {
        Told::Connection(connection) => Update::Connection {
            state: match connection {
                link::Connection::Connecting => "connecting",
                link::Connection::Online => "online",
                link::Connection::Reconnecting => "reconnecting",
                link::Connection::Unreachable(link::Why::NoAnswer) => "noAnswer",
                link::Connection::Unreachable(link::Why::ServerError) => "serverError",
                link::Connection::SignedOut => "signedOut",
            },
        },
        Told::Live { view, place: anchor, here, facts } => Update::Live {
            queue: view.queue.as_ref().map(Into::into),
            holder: view
                .queue
                .as_ref()
                .and_then(|queue| queue.lease.as_ref())
                .map(|lease| Named { id: &lease.device_id, name: &lease.device_name }),
            play_on: view.players(own_device).into_iter().map(Into::into).collect(),
            moving_to: facts.moving_to.as_deref(),
            lost: facts.lost.as_ref().map(|lost| Lost {
                device_id: &lost.device_id,
                device_name: &lost.device_name,
                kind: kind_name(lost.kind),
            }),
            next_station: view
                .end_of_queue
                .as_ref()
                .map(|next| Named { id: &next.station_id, name: &next.name }),
            place: anchor.map(place),
            here: here.as_ref().map(|here| Here {
                index: here.index,
                song_id: &here.song_id,
                playing: here.playing,
                place: place(here.place),
                gain_db: here.gain.map(|gain| gain.db),
                gain_of: here.gain.map(|gain| match gain.source {
                    GainSource::Album => "album",
                    GainSource::Song => "song",
                    GainSource::None => "none",
                }),
            }),
            now_playing_album_id: view.now_playing_album_id.as_deref(),
            can_go_next: facts.can_go_next,
            can_go_back: facts.can_go_back,
        },
        Told::Notice(said) => notice(said),
        Told::ReadPageAgain => Update::ReadPageAgain,
        Told::Songs { songs, missing } => {
            Update::Songs { songs: songs.values().map(Into::into).collect(), missing }
        }
        Told::Queues(queues) => Update::Queues { queues: all(queues) },
        Told::Colour(colour::Colour { palette, cover: of }) => {
            Update::Colour { palette: (*palette).into(), cover: cover(of) }
        }
        Told::Rated { album_id, rating } => Update::Rated { album_id, rating: *rating },
        Told::Volume { .. } => return None,
    };
    serde_json::to_string(&update).ok()
}

#[cfg(test)]
mod tests {
    use segno_client::{
        library::{AlbumOrder, LocalClock},
        player::Reason,
    };

    use super::*;

    #[test]
    fn a_palette_goes_out_and_comes_back() {
        let segno = serde_json::json!({ "raw": "#102030", "text": "#ffeedd", "onAccent": "#000001",
            "backdrop": { "color": "#800000", "strength": 0.5 } });
        let palette: api::Palette = serde_json::from_value(segno).unwrap();
        let text = serde_json::to_string(&Palette::from(palette)).unwrap();
        let expected = r#"{"raw":1056816,"text":16772829,"onAccent":1,"backdrop":8388608,"strength":0.5}"#;
        assert_eq!(text, expected);
        assert_eq!(api::Palette::from(serde_json::from_str::<Palette>(&text).unwrap()), palette);
    }

    /// REQ-BRW-03.
    #[test]
    fn neighbours_share_a_heading() {
        let album = |id: &str, letter: &str| -> Arc<api::Album> {
            Arc::new(serde_json::from_value(serde_json::json!({ "id": id, "letter": letter })).unwrap())
        };
        let albums = [album("a", "A"), album("b", "A"), album("c", "B")];
        let clock = LocalClock::now(&|_| 0);
        let list = serde_json::to_value(Albums::new(&albums, Some(3), AlbumOrder::Title, &clock)).unwrap();
        let expected = serde_json::json!([
            { "start": 0, "kind": "letter", "letter": "A" }, { "start": 2, "kind": "letter", "letter": "B" }]);
        assert_eq!((&list["headings"], &list["total"]), (&expected, &3.into()));
    }

    /// REQ-CON-07, REQ-CON-11, REQ-SND-07.
    #[test]
    fn notices_say_what_they_are_about() {
        let said = |notice| {
            let text = update(&Told::Notice(notice), "", Steady(0)).unwrap();
            let json: serde_json::Value = serde_json::from_str(&text).unwrap();
            [&json["notice"], &json["about"], &json["reason"]]
                .map(|part| part.as_str().unwrap_or("-").to_owned())
        };
        let could_not = Said::CouldNot { device: "Kitchen".into(), reason: "timeout".into() };
        assert_eq!(said(could_not), ["couldNot", "Kitchen", "timeout"]);
        assert_eq!(said(Said::Refused(Code::VersionConflict)), ["refused", "-", "queueChanged"]);
        assert_eq!(said(Said::PlaybackFailed(Reason::Broken)), ["brokeOff", "-", "-"]);
        assert_eq!(said(Said::Skipped { title: "One".into() }), ["skipped", "One", "-"]);
    }
}
