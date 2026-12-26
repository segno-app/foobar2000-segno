#pragma once

#include <algorithm>

// Every measure of the frame, in logical pixels, and the pauses that belong to them. Colours are in colours.cpp.
namespace segno::measure {

// The smallest panel (FB-UI-11): 900 x 640, the smallest window of Segno's Windows app, without the caption
constexpr int panel_least_wide = 900, panel_least_high = 608;

// The bar at the top
constexpr float bar = 48;
constexpr float bar_side = 22;    // from the panel's edge to the first and the last button
constexpr float button = 36;
constexpr float button_gap = 4;
constexpr float sign = 16;        // icons
constexpr float sign_back = 14;
constexpr float sections_gap = 8; // between Back and the sections
constexpr float section_side = 14; // left and right of a section's word
constexpr float mark_width = 16, mark_height = 3, mark_up = 1; // the short bar under the section that is shown
constexpr float search_width = 240, search_least = 100, search_height = 32, search_gap = 24;
constexpr float search_letters = 34; // from the box's edge, right of its sign

// The page
constexpr float margin = 32;
constexpr float page_top = 16;   // from the bar to the page's first line
constexpr float page_shift = 16; // the next page of tiles comes from this far beside its place
constexpr float tabs_top = 10;   // the same for a line of tabs

// The queue
constexpr float queue = 280, queue_least = 260, queue_most = 480;
constexpr float page_least = 640;      // the page beside it always has this much
constexpr float queue_over = page_least + queue_least; // in a narrower panel the queue lies over the page (REQ-QUE-01)
constexpr float queue_edge = 8;        // what can be dragged; invisible
constexpr float queue_edge_step = 16;  // one press of an arrow key
constexpr float queue_edge_slack = 3;  // a click may shake this much without being a drag
constexpr float queue_edge_rest = 0.15f; // seconds until the edge shows its line
constexpr float queue_corner = 8;
constexpr float queue_side = 24, queue_top = 18, queue_title_line = 28;
constexpr float queue_empty = 214; // what stands there while nothing is queued
constexpr float queue_row = 32, queue_album = 56, queue_album_above = 12, queue_cover = 44, queue_cover_gap = 12;
constexpr float queue_single = 48;

// Rows of songs
constexpr float plate_out = 12; // a row's plate stands out of the words' edges
constexpr float row_sign = 13, row_sign_gap = 6; // the playing sign in the place of the number, or before a name
constexpr float row_play = 11; // the height of ▶ there
constexpr float row_corner = 10, row_plate_in = 1; // of a row's plate, which stays clear of the next one's
constexpr float row_mark = 3, row_mark_high = 16, row_mark_in = 1; // the bar at the left edge of a selected row

// The player bar
constexpr float player = 64;
constexpr float player_cover = 40;
constexpr float player_play = 40, player_button = 32;
constexpr float player_wave = 480, player_wave_least = 360, player_wave_high = 32; // it gives way before the words of the playing song do
constexpr float tile_around = 6, tile_corner = 8; // the tile with the playing song: round its cover
constexpr float tile_gap = 12, tile_end = 20, tile_end_narrow = 10; // from the cover to the words, and after them
constexpr float tile_most = 400, tile_most_narrow = 200, tile_apart = 8; // as wide as its words, and clear of the buttons
constexpr float player_narrow = 1300;  // in a narrower panel song, waveform and volume give way
constexpr float player_others = 752;   // what all but the waveform takes then
constexpr float player_volume = 100, player_volume_narrow = 64;
constexpr float device_high = 32, device_side = 10, device_gap = 8; // Play On

// The results of a search
constexpr float result_high = 64, result_least = 280, result_picture = 52, result_side = 12, result_gap = 16, result_row_gap = 4;
constexpr float results_apart = 20, results_top = 8; // between the kinds, and below the tabs when there is one kind
constexpr float result_song_cover = 40, return_sign = 14;

// An album's page
// The large cover of a page that is this wide between its margins: it gives way to the words beside it (design guide §12).
constexpr float page_cover_share = 0.42f, page_cover_least = 200, page_cover_most = 400, page_gap = 40, page_words_least = 340;
constexpr float page_cover(float wide) {
    return std::clamp(static_cast<float>(static_cast<int>(std::min(wide * page_cover_share, wide - page_gap - page_words_least))), page_cover_least, page_cover_most);
}
constexpr float album_title_line = 52, album_title_up = 8; // its letters begin at the cover's edge
constexpr float page_artist_line = 28, page_facts_gap = 4, page_buttons_gap = 18, page_songs_gap = 22;
constexpr float song_row = 40, disc_row = 40;
constexpr float word_button_side = 18, word_button_end = 14, word_button_gap = 9, flat_button_side = 14, flat_button_gap = 6;
constexpr float pill_side = 15, pill_end = 18, pill_alone = 46, pill_gap = 8; // Shuffle, also with its sign only, and between it and its neighbours
constexpr float ways_button = 38;                            // beside Play, with the other ways to play
constexpr float page_caption_line = 18, comment_line = 20;    // over the title of a playlist, and under its picture
constexpr float page_stars_line = 24, details_gap = 20, details_line = 28, details_label = 92, details_label_narrow = 62, details_label_gap = 12, details_narrow = 240, details_sign = 14, details_row = 20, details_row_gap = 6;

// Artists
constexpr float artist_circle = 92, artist_apart = 20, artist_name_out = 6, artist_circle_out = 5; // in Recently played: at least so far apart, and the name and the plate may be so much wider and higher
constexpr float artists_head = 32, artists_filter_width = 240, artists_filter_height = 32; // the heading of all of them, and the filter field
constexpr float artist_row = 52, artist_row_least = 250, artist_row_gap = 16, artist_row_picture = 40, artist_row_words = 12, artist_arrow = 11, artist_arrow_end = 12;
constexpr float letter_above = 14, letter_line = 24, letter_below = 6, letter_gap = 12; // over the artists with that letter; the gap is before its line
// An artist's own page, with a picture as large as an album's cover, but its facts have room below it
constexpr float artist_title = 44, artist_title_least = 28, artist_name = 61, artist_facts = 226;
constexpr float artist_gap_narrow = 32, artist_narrow = 1000; // between picture and words
constexpr float release_first = 20, release_above = 24, release_below = 6, release_end = 24, release_count_gap = 8; // round the heading of a section, below the last one, and before a count
constexpr float release_row = 72, release_year = 38, release_cover = 64, release_gap = 14;
constexpr float order_side = 8, order_sign = 12;

// Home
constexpr float home_gap = 14, home_most = 104, home_large_gap = 24; // Recently played, and the large cover beside it
constexpr float new_gap = 24, new_most = 160;
constexpr float best_gap = 18, best_most = 116;

// Now Playing. The caption above the panel counts in what is shared out.
constexpr float caption = 32;
constexpr float playing_top = 40;          // from the panel's edge to the cover, which stands in the middle of its room
constexpr float playing_cover_most = 680, playing_cover_least = 110, playing_words_least = 340, playing_words_most = 560;
constexpr float playing_side = 40, playing_gap = 72, playing_gap_narrow = 48, playing_narrow = 1200;
constexpr float playing_low = 440;         // in a narrower column the song's title is smaller
constexpr float playing_artist = 30, playing_album = 24, playing_list_gap = 14, playing_single = 52;
constexpr float playing_cover_row = 60, playing_list_cover = 44, playing_list_corner = 5.5f, playing_list_gap_x = 14, playing_list_length = 62, playing_list_fade = 44;
constexpr float played_cover = 0.6f;
constexpr float bars_first = 11.5f, bars_width = 3.6f, bars_pitch = 5.8f, bars_corner = 1.6f;
constexpr float bars_min = 4, bars_max = 22, bars_foot_number = 30, bars_foot_cover = 41, bars_up = 30, bars_down = 2.2f;
constexpr float playing_row = 84;          // times, buttons and tools, between the cover and the waveform
constexpr float playing_play = 58, playing_inner = 60, playing_outer = 112; // from Play to Previous and Next, to Shuffle and Repeat
constexpr float playing_tool = 40, playing_tool_narrow = 32;               // from one to the next
constexpr float playing_volume = 100, playing_volume_narrow = 56, playing_volume_gap = 36, playing_volume_gap_narrow = 24;
constexpr float playing_wave_from = 416, playing_wave_share = 0.25f, playing_wave_least = 48, playing_wave_most = 136; // the share of what the panel is higher

// The sign-in page: a form in the middle, its top a little above that of an equal share
constexpr float sign_in_wide = 360, sign_in_high = 530, sign_in_least = 84, sign_in_share = 0.36f;
constexpr float sign_in_fields = 204;      // from the form's top to the first field's name
constexpr float sign_in_turn = 1;          // seconds, one turn of the ring
constexpr float logo = 88;
constexpr float field_high = 40, field_side = 12, field_name_gap = 6;
constexpr float field_message = 26;        // below each field, kept free so that nothing jumps

// The line about the connection, and other news
constexpr float news_line = 40, news_up = 16, news_side = 16;
constexpr float news_rest = 5, news_rest_undo = 8; // seconds
// A question over everything
constexpr float dialog_wide = 520, dialog_side = 24, dialog_corner = 8, dialog_button = 112, dialog_gap = 8;
constexpr float dialog_title = 28, dialog_line = 20, dialog_apart = 20;

// What the mouse carries, and where it can land
constexpr float drag_least = 4;                 // a click may shake less than this
constexpr float drag_right = 14, drag_down = 16; // from the pointer
constexpr float drag_cover = 28, drag_side = 6, drag_words = 232; // about 32 letters
constexpr float drop_line = 2, drop_scroll = 700; // the line where it lands; how fast a list scrolls at its ends, in a second

// Flyouts: Play On, the DJs, the queues
constexpr float flyout_side = 6, flyout_top = 14, flyout_away = 8, flyout_corner = 8, flyout_edge = 8; // edge: free to the panel's
constexpr float flyout_words = 12, flyout_head = 20, flyout_below = 16, flyout_head_gap = 6, flyout_note_gap = 12; // lines and what is under them
constexpr float flyout_line = 9, flyout_command = 32, flyout_most = 420;
constexpr float flyout_row_side = 10, flyout_picture_gap = 12, flyout_check = 13;
constexpr float djs_wide = 360, dj_row = 52, dj_picture = 32, dj_name = 100; // the name beside the button at most
constexpr float queues_wide = 380, queues_row = 52, queues_strip = 194;      // the strip of covers at the end of each
constexpr float strip_cover = 30, strip_gap = 4, strip_before = 20, strip_after = 30; // where it goes on it fades: at its start, at its end
constexpr float devices_wide = 300, device_row = 44, device_picture = 28;

// Menus: 6 inside, as a flyout. The line stands between two gaps.
constexpr float menu_side = 6, menu_row = 32, menu_row_side = 10, menu_sign_gap = 12, menu_line = 4;
constexpr float menu_least = 220, menu_side_least = 150, menu_keys_gap = 28; // the widths of a menu and of one at its side, at least
constexpr float menu_arrow = 10, menu_star_step = 17;
constexpr float menu_away = 8, menu_edge = 8, menu_overlap = 4; // from its button; free to the edge; what one at the side covers of the other

// Shapes
constexpr float corner = 4;       // buttons and plates
constexpr float focus_line = 2;   // the frame round what has the keyboard

// Covers in rows, and what stands on them (design guide §4)
constexpr float cover_marked = 64, cover_large = 120; // from this side on: marks, and the large set of them
constexpr float mark = 16, mark_large = 20, mark_edge = 5, mark_edge_large = 7;
constexpr float play_on_cover = 28, play_on_cover_large = 36;
constexpr float heard_least = 0.10f;    // less is not marked as unfinished
constexpr float hover_rest = 0.15f;     // seconds that the mouse rests before a cover answers
constexpr float tile_words_gap = 8, tile_words = 43, tile_line = 16, tile_row_gap = 22;
constexpr float heading_line = 28, heading_gap = 10, shelf_gap = 26;
constexpr float turn_button = 28, turn_sign = 11, turn_out = 9; // the arrows; their signs end at the covers' edge
constexpr float shelf_name_gap = 14;

constexpr float star = 17, star_gap = 5;

// The waveform and the volume
constexpr int wave_values = 200;                 // Segno's for each song
constexpr float wave_pitch = 4, wave_bar = 2;    // in the player bar
constexpr float wave_floor_bar = 0.625f;         // of the pitch, in Now Playing
constexpr float wave_time = 40;                  // the place of the time above a bar
constexpr long long seek_step = 10000;           // milliseconds, one press of an arrow key on the waveform or anywhere in Now Playing
constexpr float volume_line = 4;

// What scrolls
constexpr float scroll_strip = 34;       // where a list fades at its end
constexpr float scroll_strip_grows = 30; // the strip is full when this much of the content is beyond it
constexpr float scroll_notch = 120;      // one notch of the wheel
constexpr float scroll_bar_reach = 16;   // the scroll bar's place, right of what scrolls
constexpr float scroll_bar_width = 4, scroll_bar_least = 36;
constexpr float scroll_bar_rest = 1.2f;  // seconds that it stays after the last movement

constexpr float cover_fade = 0.12f;      // seconds that a cover takes to come in
// From page to page (FB-UI-07)
constexpr float page_open = 0.42f, page_back = 0.26f, playing_open = 0.5f, playing_close = 0.3f; // seconds of the circle
constexpr float page_edge = 0.08f; // how wide its edge is where pieces come, in parts of its whole way
constexpr float page_piece = 12;   // how much nearer to its middle a piece begins
constexpr float cover_out = 17, cover_out_damping = 0.8f, cover_home = 26; // the spring of a cover that flies
// Now Playing's way to the next song
constexpr float song_circle = 0.75f, song_wave = 0.8f; // seconds of the circle, and of the waveform from left to right
constexpr float song_wait = 1.5f;                      // that the page waits at most for the new cover's colours
constexpr float song_click = 4;                        // seconds after a click in the list that the circle still begins there
constexpr float playing_paused = 0.965f;               // how large its cover is while the music is paused
constexpr float cover_away = 2.6f;                     // how far from the eye a large cover turns and leans, in parts of its side
constexpr float cover_lean = 13;                       // degrees for one side of the cover, so half of it under a mouse at the edge

// How strong what has played is beside what is to come: a song in Now Playing, and an album in the row of covers of an earlier queue.
constexpr float played_song = 0.5f, played_album = 0.38f;

// The corners of a cover this wide (design guide §4).
constexpr float cover_corner(float side) { return side < 48 ? 4.f : side < 120 ? 6.f : 8.f; }

// Shadows: how far down they fall, how wide their edge fades (painter::shadow), and how far inside a cover's top edge
// its shadow starts (as a part of `soft`) so it never reaches the navigation bar or title bar above it.
constexpr float shade_down = 14, shade_soft = 40;           // under a large cover
constexpr float playing_shade_down = 0.035f, playing_shade_soft = 0.125f; // under Now Playing's, as parts of its side
constexpr float shade_top = 0.8f;                           // keeps the top of cover shadows clear of bars above
constexpr float over_shade_down = 10, over_shade_soft = 28; // under what lies over the page

} // namespace segno::measure
