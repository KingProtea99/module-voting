#pragma once

#include "voting/sim/VoteSystem.h"

#include <string>

// Vote screen values for a view model (assets/ui/vote_window.ui). Fill it every frame with fill(); when a row is pressed, ask
// the simulation to cast this player's vote for option `index`.
namespace voting {

MEALKIT_STRUCT(RowVm) {
    MEALKIT_FIELD(std::string, title, {}, "Option");
    MEALKIT_FIELD(std::string, votes, {}, "How many picked it (empty: none)");
    MEALKIT_FIELD(u32, index, 0, "Option number");
    MEALKIT_FIELD(bool, mine, false, "This player's vote");
};

MEALKIT_VIEWMODEL(VoteVm) {
    MEALKIT_FIELD(bool, open, false, "A vote is open");
    MEALKIT_FIELD(std::string, title, {}, "What is voted on");
    MEALKIT_FIELD(std::string, seconds, {}, "Seconds left (empty: no limit)");
    MEALKIT_LIST(RowVm, rows, kMaxOptions, "Options");
};

// The strings file line of a key when there is one, otherwise the text itself. `strings` has has(key) and get(key).
template <class Strings>
inline std::string textOf(const Strings& strings, const std::string& key) {
    if (strings.has(key)) return std::string(strings.get(key));
    return key;
}

template <class Strings>
inline void fill(VoteVm& vm, const Poll& poll, const Files& files, u32 player, const Strings& strings) {
    vm.open = open(poll) && poll.ballot <= files.book.ballots;
    vm.rowsCount = 0;
    vm.title.clear();
    vm.seconds.clear();
    if (!vm.open) return;
    const u32 ballot = poll.ballot - 1, rate = mealkit::reflect::tickRate();
    vm.title = textOf(strings, files.titles[ballot]);
    if (poll.left) vm.seconds = std::to_string((poll.left + rate - 1) / rate);
    for (u32 o = 0; o < files.book.options[ballot]; ++o) {
        RowVm& row = vm.rows[vm.rowsCount++];
        row.title = textOf(strings, files.optionTitles[ballot][o]);
        const u32 n = votes(poll, o);
        row.votes = n ? std::to_string(n) : std::string();
        row.index = o;
        row.mine = player < kMaxVoters && poll.choice[player] == o + 1;
    }
}

} // namespace voting
