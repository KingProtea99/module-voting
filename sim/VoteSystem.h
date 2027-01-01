#pragma once

#include "voting/sim/Voting.h"

#include "mealkit/core/Composition.h"

#include <string>
#include <string_view>
#include <vector>

// The registered system (sim/VoteSystem.cpp, docs/index.md "Designer surface"): its ballots are the project's assets/vote/*.vote files
namespace voting {

// What the files hold. View code reads it with runner.fileData<voting::Files>("voting")
struct Files {
    Book book;
    u32 numbering = 0; // changes when ballots or options are numbered differently
    std::vector<std::string> names;
    std::vector<std::string> titles;                    // per ballot: a strings key or the text
    std::vector<std::vector<std::string>> options;      // per ballot: option names
    std::vector<std::vector<std::string>> optionTitles; // per ballot: a strings key or the text
    std::vector<std::string> picks;                     // "ballot.option", every one

    u32 find(std::string_view name) const {
        for (u32 i = 0; i < names.size(); ++i)
            if (names[i] == name) return i;
        return kNone;
    }
    // "map.forest": ballot and option
    bool pick(std::string_view name, u32& ballot, u32& option) const {
        const size_t dot = name.find('.');
        if (dot == std::string_view::npos) return false;
        ballot = find(name.substr(0, dot));
        if (ballot == kNone) return false;
        for (option = 0; option < options[ballot].size(); ++option)
            if (options[ballot][option] == name.substr(dot + 1)) return true;
        return false;
    }
    const char* pickName(u32 ballot, u32 option) const {
        for (u32 i = 0, at = 0; i < options.size(); at += static_cast<u32>(options[i++].size()))
            if (i == ballot) return picks[at + option].c_str();
        return nullptr;
    }
};

// Reads .vote texts. Also usable without composition.
bool read(Files& out, const std::vector<mealkit::systems::SourceFile>& files, mealkit::systems::FileNames& names, std::vector<std::string>& errors);

MEALKIT_STRUCT(Tuning) {
    MEALKIT_FIELD(u32, voteSeconds, 20, "Seconds a vote stays open (0: until closed)|range=0..600");
    MEALKIT_FIELD(u32, endWhenAll, 1, "1: close as soon as everyone voted|range=0..1");
};

// State of the registered system
MEALKIT_STRUCT(Voting) {
    MEALKIT_FIELD(Poll, poll, {}, "Poll");
    MEALKIT_FIELD(u32, files, 0, "Which vote files the numbers belong to");
};

inline const Voting* votingOf(const mealkit::systems::ComponentStore& parts, const char* kind = mealkit::systems::kMatchKind, u32 slot = 0) {
    return parts.find<Voting>(kind, slot, "voting");
}

} // namespace voting
