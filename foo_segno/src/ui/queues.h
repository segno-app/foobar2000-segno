#pragma once

#include "ui/flyout.h"
#include "ui/page.h"
#include "ui/question.h"

#include <ctime>

namespace segno {

// The Queues menu: the earlier queues, each with the covers around the place where it stopped, and what is done with the live one
// (design guide §6, REQ-QUE-05).
flyout_look queues_look();
flyout_content queues_of(const page_tools& t, std::function<void()> save);

// Save Queue as Playlist (REQ-QUE-05): asks for the name. Nothing: nothing is queued.
std::optional<question> save_queue(const page_tools& t);
std::wstring name_for(const live& l, std::time_t now); // of its albums: "A", "A, B", "A + 3 more"; without any the day

} // namespace segno
