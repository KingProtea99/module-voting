// Registers voting for module composition (docs/index.md "Designer surface")
#include "voting/sim/VoteSystem.h"

#include "mealkit/core/Hash.h"
#include "mealkit/core/SystemRegistry.h"
#include "mealkit/core/TextFormat.h"

namespace voting {

using mealkit::f32;
using mealkit::systems::Components;
using mealkit::systems::Context;
using mealkit::systems::FileNames;
using mealkit::systems::kNoObject;
using mealkit::systems::SourceFile;

namespace {

inline constexpr mealkit::text::Format kFormat{"vote", 1};

enum Event : u32 { kOpened, kVoted, kDecided, kNobody };
enum Action : u32 { kOpen, kCast, kClose, kCancel, kDrop };

} // namespace

bool read(Files& out, const std::vector<SourceFile>& files, FileNames& names, std::vector<std::string>& errors) {
    const size_t before = errors.size();
    out = {};
    for (const SourceFile& f : files) {
        std::vector<mealkit::text::Block> blocks;
        mealkit::text::readBlocks(f.text, kFormat, f.asset, "ballot", blocks, errors);
        for (const mealkit::text::Block& b : blocks) {
            const std::string where = f.asset + "(" + std::to_string(b.line) + "): ";
            if (out.find(b.name) != kNone || b.name.find('.') != std::string::npos) {
                errors.push_back(where + "'" + b.name + "' is taken or has a dot");
                continue;
            }
            if (out.book.ballots >= kMaxBallots) {
                errors.push_back(where + "more than " + std::to_string(kMaxBallots) + " ballots");
                continue;
            }
            std::string title = b.name;
            std::vector<std::string> options, titles;
            for (const auto& [key, value] : b.fields) {
                if (key == "title") title = value;
                else if (key == "option" && !value.empty()) {
                    std::string_view rest;
                    const std::string name(mealkit::text::firstWord(value, rest));
                    bool taken = name.find('.') != std::string::npos;
                    for (const std::string& o : options) taken = taken || o == name;
                    if (taken) errors.push_back(where + "option '" + name + "' is twice or has a dot");
                    else {
                        options.push_back(name);
                        titles.emplace_back(rest.empty() ? std::string_view(name) : rest);
                    }
                } else errors.push_back(where + "can't read '" + key + " " + value + "'");
            }
            if (options.empty() || options.size() > kMaxOptions)
                errors.push_back(where + "'" + b.name + "' needs 1 to " + std::to_string(kMaxOptions) + " options");
            out.book.options[out.book.ballots++] = static_cast<u32>(options.size());
            out.names.push_back(b.name);
            out.titles.push_back(title);
            for (const std::string& o : options) out.picks.push_back(b.name + "." + o);
            out.options.push_back(options);
            out.optionTitles.push_back(titles);
        }
    }
    if (errors.size() != before) out = {};
    mealkit::Hasher h;
    for (const std::string& n : out.names) h.bytes(n.data(), n.size() + 1);
    h.bytes("|", 1);
    for (const std::string& n : out.picks) h.bytes(n.data(), n.size() + 1);
    out.numbering = static_cast<u32>(h.value ^ (h.value >> 32));
    names.with = out.names;
    names.with.insert(names.with.end(), out.picks.begin(), out.picks.end());
    names.events = names.with;
    return errors.size() == before;
}

namespace {

void attach(Context& c, Voting& v, u32) {
    v = {};
    v.files = c.dataAs<Files>().numbering;
}

void decide(Context& c, Voting& v, u32 slot) {
    const Files& files = c.dataAs<Files>();
    const u32 ballot = v.poll.ballot - 1;
    const u32 winner = close(v.poll, files.book);
    if (winner == kNone) c.emit(kNobody, slot, kNoObject, 1.0f, files.names[ballot].c_str());
    else c.emit(kDecided, slot, kNoObject, 1.0f, files.pickName(ballot, winner));
}

void stepAll(Context& c, Components<Voting> all) {
    all.forEach([&](Voting& v, u32 slot) {
        if (v.files != c.dataAs<Files>().numbering) attach(c, v, slot);
        if (step(v.poll, c.tuningAs<Tuning>().endWhenAll != 0)) decide(c, v, slot);
    });
}

// open: Context::name is the ballot, the amount how many players vote (numbers 1 to amount).
// cast: the name is ballot.option, the amount the player from 1. drop: the amount is the player.
bool act(Context& c, Voting& v, u32 slot, u32 action, f32 amount) {
    const Files& files = c.dataAs<Files>();
    if (v.files != files.numbering) attach(c, v, slot);
    const u32 n = amount >= 1.0f && amount <= static_cast<f32>(kMaxVoters) ? static_cast<u32>(amount) : 0;
    switch (action) {
    case kOpen: {
        const u32 ballot = c.name ? files.find(c.name) : kNone;
        const u32 voters = n >= kMaxVoters ? 0xFFFFFFFFu : (1u << n) - 1u;
        const u32 ticks = c.tuningAs<Tuning>().voteSeconds * mealkit::reflect::tickRate();
        if (ballot == kNone || !begin(v.poll, files.book, ballot, voters, ticks)) return false;
        c.emit(kOpened, slot, kNoObject, 1.0f, files.names[ballot].c_str());
        return true;
    }
    case kCast: {
        u32 ballot = 0, option = 0;
        if (!n || !c.name || !files.pick(c.name, ballot, option) || v.poll.ballot != ballot + 1) return false;
        if (cast(v.poll, files.book, n - 1, option) != Result::Ok) return false;
        c.emit(kVoted, slot, n - 1, 1.0f, files.pickName(ballot, option));
        return true;
    }
    case kClose:
        if (!open(v.poll)) return false;
        decide(c, v, slot);
        return true;
    case kCancel: return cancel(v.poll);
    case kDrop: return n && drop(v.poll, n - 1);
    default: return false;
    }
}

} // namespace

MEALKIT_SYSTEM(voting, "voting") {
    system.match = true;
    system.component<Voting>();
    system.tuningType<Tuning>();
    system.files<Files, &read>("vote", ".vote");
    system.events = {"opened", "voted", "decided", "nobody"};
    system.actions = {"open", "cast", "close", "cancel", "drop"};
    system.named = {"open", "cast"};
    system.onInit<Voting, &attach>();
    system.onStep<Voting, &stepAll>();
    system.onAct<Voting, &act>();
}

} // namespace voting
