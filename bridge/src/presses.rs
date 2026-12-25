//! What the user does, read from the JSON of `include/segno_bridge.h`.

use segno_client::{
    api,
    client::Client,
    colour,
    machine::{
        edit,
        lane::{self, PressId},
    },
};
use serde::Deserialize;

#[derive(Clone, Copy, Deserialize)]
#[serde(rename_all = "camelCase", deny_unknown_fields)]
pub enum Order {
    Discography,
    Newest,
    Best,
}

impl From<Order> for lane::ArtistOrder {
    fn from(order: Order) -> Self {
        match order {
            Order::Discography => Self::Discography,
            Order::Newest => Self::Newest,
            Order::Best => Self::Best,
        }
    }
}

#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
pub struct Artist {
    id: String,
    order: Order,
    #[serde(default)]
    shuffle: bool,
}

/// What becomes the live queue.
#[derive(Deserialize)]
#[serde(rename_all = "camelCase", deny_unknown_fields)]
pub enum Load {
    Album(String),
    Playlist(String),
    Station(String),
    Songs { ids: Vec<String>, name: Option<String> },
    Artist(Artist),
}

impl From<Load> for lane::Load {
    fn from(load: Load) -> Self {
        match load {
            Load::Album(id) => Self::Album(id),
            Load::Playlist(id) => Self::Playlist(id),
            Load::Station(id) => Self::Station(id),
            Load::Songs { ids, name } => Self::Songs { ids, name },
            Load::Artist(Artist { id, order, shuffle }) => Self::Artist { id, order: order.into(), shuffle },
        }
    }
}

/// What goes into the live queue.
#[derive(Deserialize)]
#[serde(rename_all = "camelCase", deny_unknown_fields)]
pub enum Songs {
    Ids(Vec<String>),
    Album(String),
    Playlist(String),
    Artist(Artist),
}

impl From<Songs> for edit::Songs {
    fn from(songs: Songs) -> Self {
        match songs {
            Songs::Ids(ids) => Self::Ids(ids),
            Songs::Album(id) => Self::Album(id),
            Songs::Playlist(id) => Self::Playlist(id),
            Songs::Artist(Artist { id, order, shuffle }) => Self::Artist { id, order: order.into(), shuffle },
        }
    }
}

/// What the page in front has to say about the colour (REQ-COL-01).
#[derive(Deserialize)]
#[serde(rename_all = "camelCase", deny_unknown_fields)]
pub enum Page {
    Playing,
    Loading,
    Own { cover: Option<api::Cover>, palette: Option<api::Palette> },
}

#[derive(Deserialize)]
#[serde(tag = "press", rename_all = "camelCase", rename_all_fields = "camelCase", deny_unknown_fields)]
pub enum Press {
    // With braces, serde refuses unknown members here too.
    Play {},
    PlayHere {},
    Pause {},
    PauseHere {},
    Next {},
    Previous {},
    Seek {
        ms: u64,
    },
    Jump {
        index: usize,
        song_id: String,
    },
    Load {
        what: Load,
        index: usize,
        #[serde(default)]
        ms: u64,
    },
    New {},
    Switch {
        queue_id: String,
    },
    SkipAlbum {},
    Dislike {
        album_id: Option<String>,
    },
    Shuffle {
        on: bool,
    },
    Repeat {
        mode: api::Repeat,
    },
    Transfer {
        device_id: String,
    },
    Append {
        songs: Songs,
    },
    PlayNext {
        songs: Songs,
    },
    Insert {
        songs: Songs,
        at: usize,
        before: Option<String>,
        after: Option<String>,
    },
    Remove {
        indices: Vec<usize>,
        song_ids: Vec<String>,
    },
    Move {
        indices: Vec<usize>,
        song_ids: Vec<String>,
        to: usize,
    },
    Rate {
        album_id: String,
        rating: u8,
        was: u8,
    },
    Showing {
        page: Page,
    },
    TryAgain {},
    /// The network came back, or the computer woke (REQ-SES-06).
    Woke {},
}

impl Press {
    /// `None`: the core says nothing about what becomes of it.
    pub fn tell(self, client: &Client) -> Option<PressId> {
        let press = match self {
            Self::Rate { album_id, rating, was } => {
                client.rate(&album_id, rating, was);
                return None;
            }
            Self::Showing { page } => {
                client.showing(match page {
                    Page::Playing => colour::Showing::Playing,
                    Page::Loading => colour::Showing::Loading,
                    Page::Own { cover, palette } => colour::Showing::Own { cover, palette },
                });
                return None;
            }
            Self::TryAgain {} => {
                client.connect();
                return None;
            }
            Self::Woke {} => {
                client.woke();
                return None;
            }
            Self::Play {} => lane::Press::Play,
            Self::PlayHere {} => lane::Press::PlayHere,
            Self::Pause {} => lane::Press::Pause,
            Self::PauseHere {} => lane::Press::PauseHere,
            Self::Next {} => lane::Press::Next,
            Self::Previous {} => lane::Press::Previous,
            Self::Seek { ms } => lane::Press::Seek { position_ms: ms },
            Self::Jump { index, song_id } => lane::Press::Jump { index, song_id },
            Self::Load { what, index, ms } => lane::Press::Load { what: what.into(), index, position_ms: ms },
            Self::New {} => lane::Press::New,
            Self::Switch { queue_id } => lane::Press::Switch { queue_id, index: None, here: false },
            Self::SkipAlbum {} => lane::Press::SkipAlbum,
            Self::Dislike { album_id } => lane::Press::Dislike { album_id },
            Self::Shuffle { on } => lane::Press::Shuffle(on),
            Self::Repeat { mode } => lane::Press::Repeat(mode),
            Self::Transfer { device_id } => lane::Press::Transfer { device_id },
            Self::Append { songs } => lane::Press::Edit(edit::Edit::Append(songs.into())),
            Self::PlayNext { songs } => lane::Press::Edit(edit::Edit::PlayNext(songs.into())),
            Self::Insert { songs, at, before, after } => lane::Press::Edit(edit::Edit::Insert {
                songs: songs.into(),
                place: edit::Place { at, before, after },
            }),
            Self::Remove { indices, song_ids } => lane::Press::Edit(edit::Edit::Remove { indices, song_ids }),
            Self::Move { indices, song_ids, to } => {
                lane::Press::Edit(edit::Edit::Move { indices, song_ids, to })
            }
        };
        Some(client.press(press))
    }
}
