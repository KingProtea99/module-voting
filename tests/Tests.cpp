// Voting module tests: rules, loading and its problems, the registered system, the screen's values, the example.
#include "voting/sim/VoteSystem.h"
#include "voting/view/VotingView.h"

#include "mealkit/core/Composition.h"
#include "mealkit/core/Hash.h"
#include "mealkit/platform/Paths.h"

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <type_traits>

static int g_failed = 0;
#define CHECK(x)                                                                                                       \
    do {                                                                                                               \
        if (!(x)) {                                                                                                    \
            std::printf("%s(%d): FAIL %s\n", __FILE__, __LINE__, #x);                                                  \
            ++g_failed;                                                                                                \
        }                                                                                                              \
    } while (0)

using namespace voting;
namespace sys = mealkit::systems;

static_assert(std::is_trivially_copyable_v<Poll> && !mealkit::reflect::hasStringField<Poll>());

struct NoStrings {
    bool has(const std::string&) const { return false; }
    std::string get(const std::string&) const { return {}; }
};

static std::string slurp(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    std::stringstream text;
    text << in.rdbuf();
    return text.str();
}

static void all() {
    Files files;
    sys::FileNames names;
    std::vector<std::string> errors;
    const char* bad = "@format vote 1\nballot a.b\n  option x\nballot c\nballot d\n  option x\n  option x\n";
    CHECK(!read(files, {{"vote/bad.vote", bad}}, names, errors) && files.book.ballots == 0 && errors.size() == 3);
    errors.clear();
    CHECK(read(files, {{"vote/l.vote", slurp(std::string(VOTING_MODULE_DIR) + "/docs/examples/lobby.vote")}}, names, errors));
    CHECK(files.book.ballots == 3 && files.book.options[0] == 3 && files.optionTitles[0][1] == "Old school" && files.picks.size() == 6);
    const Book& book = files.book;
    u32 ballot = 0, option = 0;
    CHECK(files.pick("mode.race", ballot, option) && ballot == 1 && option == 1 && !files.pick("mode.golf", ballot, option));
    CHECK(std::strcmp(files.pickName(1, 1), "mode.race") == 0);
    Poll p;
    CHECK(cast(p, book, 0, 0) == Result::Closed && !begin(p, book, 9, 1, 0) && begin(p, book, 0, 0b111, 0));
    CHECK(!begin(p, book, 1, 0b111, 0) && p.ballot == 1); // one vote at a time
    CHECK(cast(p, book, 0, 2) == Result::Ok && cast(p, book, 5, 0) == Result::NotVoter && cast(p, book, 1, 7) == Result::Unknown && !allVoted(p));
    CHECK(cast(p, book, 1, 2) == Result::Ok && cast(p, book, 2, 0) == Result::Ok && allVoted(p) && votes(p, 2) == 2);
    VoteVm vm;
    fill(vm, p, files, 2, NoStrings{});
    CHECK(vm.open && vm.title == "Next map" && vm.rowsCount == 3 && vm.rows[0].mine && vm.rows[2].votes == "2" && vm.rows[1].votes.empty());
    CHECK(close(p, book) == 2 && !open(p) && p.decided == 1 && p.winner == 3 && close(p, book) == kNone);
    // A tie goes to one of the tied, the same every time
    Poll a, b;
    for (Poll* q : {&a, &b}) {
        begin(*q, book, 0, 0b11, 0);
        cast(*q, book, 0, 0);
        cast(*q, book, 1, 1);
    }
    const u32 first = close(a, book);
    CHECK(first < 2 && close(b, book) == first);
    CHECK(begin(p, book, 2, 0b11, 2) && !step(p, true) && step(p, true) && close(p, book) == kNone && !p.winner);
    CHECK(begin(p, book, 2, 0b11, 0) && cast(p, book, 0, 0) == Result::Ok && !step(p, true) && drop(p, 1) && step(p, true) && cancel(p) && !cancel(p));

    namespace fs = std::filesystem;
    const fs::path dir = fs::temp_directory_path() / "mealkit_voting_tests";
    fs::remove_all(dir);
    fs::create_directories(dir / "assets/vote");
    std::ofstream(dir / "assets/vote/a.vote", std::ios::binary) << "@format vote 1\nballot map\n  option harbor\n  option school\n";
    const std::string before = mealkit::projectRoot();
    mealkit::setProjectRoot(dir.string());
    sys::Composition composition;
    errors.clear();
    CHECK(sys::parseComposition("@format compose 1\nkind Match\n  use voting\norder\n  voting\n", "game.compose", composition, errors));
    sys::Runner runner;
    sys::ComponentStore parts;
    CHECK(runner.setup(composition, {}, parts, errors));
    for (const std::string& e : errors) std::printf("%s\n", e.c_str());
    const auto act = [&](const char* action, float amount, const char* with) { return runner.actMatch(parts, "voting", action, amount, 1, with); };
    runner.clearEvents();
    CHECK(!act("cast", 1, "map.harbor") && act("open", 2, "map") && act("cast", 1, "map.school") && !act("cast", 3, "map.school") && !act("cast", 2, "map"));
    CHECK(act("cast", 2, "map.school") && act("close", 1, nullptr) && !act("close", 1, nullptr));
    CHECK(runner.events().size() == 4 && std::strcmp(runner.events()[3].event.name, "map.school") == 0);
    const Voting* v = votingOf(parts);
    CHECK(v && v->poll.winner == 2);
    mealkit::setProjectRoot(before);
    fs::remove_all(dir);
}

int main() {
    all();
    if (g_failed) {
        std::printf("%d check(s) failed\n", g_failed);
        return 1;
    }
    std::printf("voting tests passed\n");
    return 0;
}
