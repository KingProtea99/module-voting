// A lobby picking the next map.
#include "voting/sim/Voting.h"

#include "mealkit/editor/ModuleDemo.h"

namespace {

using mealkit::u32;
using namespace voting;

constexpr const char* kMaps[] = {"Harbor", "Old school", "Shrine"};
constexpr const char* kPlayers[] = {"You", "Mira", "Juno", "Rin"};

Book demoBook() {
    Book book;
    book.ballots = 1;
    book.options[0] = 3;
    return book;
}

} // namespace

MEALKIT_MODULE_DEMO(voting_demo, "voting", "Vote for the next map") {
    static mealkit::editor::ModuleDemo demo = mealkit::editor::ModuleDemo::atGameRate();
    static Book book = demoBook();
    static Poll poll;

    const u32 rate = mealkit::reflect::tickRate();
    const u32 steps = demo.begin(window, "Players vote on maps or modes, or say they are ready. Ties are broken the same on every machine.");
    const auto open_ = [&] {
        begin(poll, book, 0, 0b1111, rate * 12);
        demo.event("the vote is open");
    };
    if (demo.restarted()) {
        poll = {};
        open_();
    }
    const auto decide = [&] {
        const u32 winner = close(poll, book);
        if (winner == kNone) demo.event("nobody voted");
        else demo.event("next map: %s", kMaps[winner]);
    };
    for (u32 i = 0; i < steps; ++i) {
        demo.nextTick();
        if (step(poll, true)) decide();
    }

    demo.beginMain();
    char words[96];
    if (open(poll)) std::snprintf(words, sizeof(words), "Next map: %u s left", (poll.left + rate - 1) / rate);
    else std::snprintf(words, sizeof(words), "Next map: %s", poll.winner ? kMaps[poll.winner - 1] : "-");
    demo.section(words);
    for (u32 o = 0; o < 3; ++o) {
        const u32 n = votes(poll, o);
        std::snprintf(words, sizeof(words), "%s    %u%s", kMaps[o], n, !open(poll) && poll.winner == o + 1 ? "    winner!" : "");
        demo.bar(static_cast<float>(n) / 4.0f, words, ImGui::GetFontSize() * 2.4f);
    }
    demo.section("Players");
    for (u32 p = 0; p < 4; ++p) ImGui::Text("%s: %s", kPlayers[p], poll.choice[p] ? kMaps[poll.choice[p] - 1] : "thinking...");
    demo.endMain();

    demo.beginSide();
    demo.section("Your vote");
    const auto vote = [&](u32 player, u32 option) {
        if (cast(poll, book, player, option) == Result::Ok) demo.event("%s: %s", kPlayers[player], kMaps[option]);
    };
    for (u32 o = 0; o < 3; ++o)
        if (demo.button(kMaps[o], -FLT_MIN)) vote(0, o);
    demo.section("The others");
    if (demo.button("Mira picks Shrine", -FLT_MIN)) vote(1, 2);
    if (demo.button("Juno picks Harbor", -FLT_MIN)) vote(2, 0);
    if (demo.button("Rin picks Shrine", -FLT_MIN)) vote(3, 2);
    if (demo.button("New vote", -FLT_MIN)) open_();
    demo.endSide();

    demo.lookFor({{"Change your vote", "Only your last choice counts."}, {"Let everyone vote", "The vote closes at once."}});
    demo.events();
    demo.code("voting::cast(state.poll, book, player, option); // from the player's confirmed command\n"
              "if (voting::step(state.poll, true)) startMap(voting::close(state.poll, book));");
}
