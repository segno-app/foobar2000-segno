//! The JSON of `include/segno_bridge.h`: the core writes its own data under the names of Segno's contract. This adds what
//! the core works out beside them, and what an update is about.

use std::sync::Arc;

use segno_client::{
    api::{self, LastPlayer, LiveView},
    blocks,
    client::Update as Told,
    colour,
    http::Code,
    library::{self, Versions},
    machine::{
        Steady,
        lane::{AddFailure, Notice as Said, Outcome},
        link,
        list::GainSource,
        live::Anchor,
    },
    player::Reason,
};
use serde::Serialize;

/// So many whole covers fit into a row of the menu of queues, as in the desktop apps (REQ-QUE-05).
const COVERS_IN_ROW: usize = 5;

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

/// Albums in an order, all or the first ones.
#[derive(Serialize)]
pub struct Albums<'a> {
    albums: &'a [Arc<api::Album>],
    headings: Vec<Group>,
}

impl<'a> Albums<'a> {
    pub fn new(
        albums: &'a [Arc<api::Album>],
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
        Self { albums, headings }
    }
}

#[derive(Serialize)]
pub struct ArtistPage<'a> {
    #[serde(flatten)]
    page: &'a library::ArtistPage,
    /// The part of the page that each album belongs to.
    sections: Vec<&'static str>,
}

impl<'a> From<&'a library::ArtistPage> for ArtistPage<'a> {
    fn from(page: &'a library::ArtistPage) -> Self {
        let section = |album: &Arc<api::Album>| match library::Section::of(album) {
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
        };
        Self { page, sections: page.albums.iter().map(section).collect() }
    }
}

/// An earlier queue, with the albums that a row of the menu shows (REQ-QUE-05).
#[derive(Serialize)]
#[serde(rename_all = "camelCase")]
struct EarlierQueue<'a> {
    #[serde(flatten)]
    queue: &'a library::EarlierQueue,
    shown_from: usize,
    shown_to: usize,
}

impl<'a> From<&'a library::EarlierQueue> for EarlierQueue<'a> {
    fn from(queue: &'a library::EarlierQueue) -> Self {
        let sight = queue.in_sight(COVERS_IN_ROW);
        Self { queue, shown_from: sight.start, shown_to: sight.end }
    }
}

/// Songs of one album that show as a block (REQ-QUE-02).
#[derive(Serialize)]
struct Block {
    start: usize,
    count: usize,
}

fn blocks(queue: &api::Queue) -> Vec<Block> {
    let block = |part| match part {
        blocks::Part::Album(items) => Some(Block { start: items.start, count: items.len() }),
        blocks::Part::Song(_) => None,
    };
    blocks::parts(&queue.album_ids).into_iter().filter_map(block).collect()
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
    index: Option<usize>,
    song_id: &'a str,
    playing: bool,
    #[serde(flatten)]
    place: Place,
    gain_db: Option<f64>,
    /// `album`, `song`, or `none` when Segno has no value.
    gain_of: Option<&'static str>,
}

// Each one is written at once and goes nowhere.
#[allow(clippy::large_enum_variant)]
#[derive(Serialize)]
#[serde(tag = "type", rename_all = "camelCase", rename_all_fields = "camelCase")]
enum Update<'a> {
    Connection {
        state: &'static str,
    },
    Versions {
        versions: &'static str,
    },
    Live {
        #[serde(flatten)]
        view: &'a LiveView,
        blocks: Vec<Block>,
        /// The choices of Play On, in their order (REQ-CON-08).
        play_on: Vec<&'a api::Device>,
        moving_to: Option<&'a str>,
        lost: Option<&'a LastPlayer>,
        place: Option<Place>,
        here: Option<Here<'a>>,
        can_go_next: bool,
        can_go_back: bool,
    },
    Notice {
        notice: &'static str,
        /// A device, a title or an album id, see the header.
        about: Option<&'a str>,
        reason: Option<&'a str>,
    },
    Pressed {
        press: u64,
        outcome: &'static str,
    },
    ReadPageAgain,
    Songs {
        songs: Vec<&'a Arc<api::Song>>,
        missing: &'a [String],
    },
    Queues {
        queues: Vec<EarlierQueue<'a>>,
    },
    Colour {
        palette: &'a api::Palette,
        cover: Option<&'a api::Cover>,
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
        Said::NotAdded(failure) => {
            let reason = match failure {
                AddFailure::NoAnswer => "noAnswer",
                AddFailure::Gone => "gone",
                AddFailure::Failed => "failed",
                AddFailure::Empty => "empty",
            };
            ("notAdded", None, Some(reason))
        }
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
                link::Connection::Unreachable(link::Why::WrongVersion) => "wrongVersion",
                link::Connection::SignedOut => "signedOut",
            },
        },
        Told::Versions(versions) => Update::Versions {
            versions: match versions {
                Versions::Fit => "fit",
                Versions::AppTooOld => "appTooOld",
                Versions::ServerTooOld => "serverTooOld",
            },
        },
        Told::Live { view, place: anchor, here, facts } => Update::Live {
            view,
            blocks: view.queue.as_ref().map(blocks).unwrap_or_default(),
            play_on: view.players(own_device),
            moving_to: facts.moving_to.as_deref(),
            lost: facts.lost.as_ref(),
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
            can_go_next: facts.can_go_next,
            can_go_back: facts.can_go_back,
        },
        Told::Notice(said) => notice(said),
        Told::Pressed { id, outcome } => Update::Pressed {
            press: id.0,
            outcome: match outcome {
                Outcome::Done => "done",
                Outcome::GivenUp => "givenUp",
                Outcome::Failed => "failed",
            },
        },
        Told::ReadPageAgain => Update::ReadPageAgain,
        Told::Songs { songs, missing } => Update::Songs { songs: songs.values().collect(), missing },
        Told::Queues(queues) => Update::Queues { queues: queues.iter().map(Into::into).collect() },
        Told::Colour(colour::Colour { palette, cover }) => Update::Colour { palette, cover: cover.as_ref() },
        Told::Rated { album_id, rating } => Update::Rated { album_id, rating: *rating },
        Told::Volume { .. } => return None,
    };
    // Its text has only the kind of the mistake: Segno's data holds nothing secret, but a log is no place for it.
    let failed = |error: &serde_json::Error| tracing::error!(%error, "an update that cannot be written");
    serde_json::to_string(&update).inspect_err(failed).ok()
}

#[cfg(test)]
mod tests {
    use segno_client::{
        library::{AlbumOrder, LocalClock},
        player::Reason,
    };

    use super::*;

    /// REQ-BRW-03.
    #[test]
    fn neighbours_share_a_heading() {
        let album = |id: &str, letter: &str| -> Arc<api::Album> {
            Arc::new(serde_json::from_value(serde_json::json!({ "id": id, "letter": letter })).unwrap())
        };
        let albums = [album("a", "A"), album("b", "A"), album("c", "B")];
        let clock = LocalClock::now(&|_| 0);
        let list = serde_json::to_value(Albums::new(&albums, AlbumOrder::Title, &clock)).unwrap();
        let expected = serde_json::json!([
            { "start": 0, "kind": "letter", "letter": "A" }, { "start": 2, "kind": "letter", "letter": "B" }]);
        assert_eq!(list["headings"], expected);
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
        assert_eq!(said(Said::NotAdded(AddFailure::Gone)), ["notAdded", "-", "gone"]);
    }
}
