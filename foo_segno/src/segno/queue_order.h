#pragma once

#include <algorithm>
#include <iterator>
#include <vector>

namespace segno {

// foobar2000's playback queue while Segno plays (FB-PLY-06): our next song, then what was set aside of the user's, then what the user
// has added since. `there` is what the queue holds now.
template <class Item, class Is>
std::vector<Item> queue_order(std::vector<Item> there, const std::vector<Item>& set_aside, Is is_ours) {
    const auto added = std::ranges::stable_partition(there, is_ours).begin();
    there.insert(added, set_aside.begin(), set_aside.end());
    return there;
}

} // namespace segno
