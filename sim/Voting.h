#pragma once

#include "mealkit/core/Reflect.h"

// Voting (docs/index.md): players pick a map or a mode, or say they are ready. The ballots are the Book (from the .vote files,
// not state). The state (Poll) is integers only, so it hashes, snapshots and rolls back like any other field: one per match.
namespace voting {

using mealkit::u32;
using mealkit::u64;
using mealkit::u8;

inline constexpr u32 kMaxBallots = 8;
inline constexpr u32 kMaxOptions = 8;
inline constexpr u32 kMaxVoters = 32;
inline constexpr u32 kNone = 0xFFFFFFFFu;

struct Book {
    u32 options[kMaxBallots] = {}; // how many each ballot has
    u32 ballots = 0;
};

MEALKIT_STRUCT(Poll) {
    MEALKIT_FIELD(u32, ballot, 0, "Open ballot + 1 (0: none)");
    MEALKIT_FIELD(u32, voters, 0, "Who may vote, one bit per player");
    MEALKIT_FIELD(u32, left, 0, "Ticks left (0: no limit)");
    MEALKIT_ARRAY(u32, kMaxVoters, choice, "Option + 1 per player");
    MEALKIT_FIELD(u32, decided, 0, "Ballot + 1 of the last result");
    MEALKIT_FIELD(u32, winner, 0, "Its winning option + 1 (0: nobody voted)");
    MEALKIT_FIELD(u32, held, 0, "Polls held, for breaking ties");
};

MEALKIT_ENUM(Result, u8, Ok, Closed, NotVoter, Unknown)

inline bool open(const Poll& p) { return p.ballot != 0; }

// Opens a ballot for the players in `voters`, closing an open one without a result
inline bool begin(Poll& p, const Book& book, u32 ballot, u32 voters, u32 ticks) {
    if (ballot >= book.ballots || !voters || open(p)) return false; // close or cancel the open one first
    p.ballot = ballot + 1;
    p.voters = voters;
    p.left = ticks;
    for (u32 i = 0; i < kMaxVoters; ++i) p.choice[i] = 0;
    ++p.held;
    return true;
}

// A vote, or a change of mind
inline Result cast(Poll& p, const Book& book, u32 player, u32 option) {
    if (!open(p)) return Result::Closed;
    if (player >= kMaxVoters || !((p.voters >> player) & 1u)) return Result::NotVoter;
    if (option >= book.options[p.ballot - 1]) return Result::Unknown;
    p.choice[player] = option + 1;
    return Result::Ok;
}

inline u32 votes(const Poll& p, u32 option) {
    u32 n = 0;
    for (u32 i = 0; i < kMaxVoters; ++i) n += ((p.voters >> i) & 1u) && p.choice[i] == option + 1 ? 1u : 0u;
    return n;
}

inline bool allVoted(const Poll& p) {
    if (!open(p)) return false;
    for (u32 i = 0; i < kMaxVoters; ++i)
        if (((p.voters >> i) & 1u) && !p.choice[i]) return false;
    return true;
}

// For a player who left. Their vote goes with them.
inline bool drop(Poll& p, u32 player) {
    if (player >= kMaxVoters || !((p.voters >> player) & 1u)) return false;
    p.voters &= ~(1u << player);
    p.choice[player] = 0;
    return true;
}

// Counts and closes. The most votes win; a tie is picked from the tied ones by how many polls were held, the same everywhere.
// Returns the winning option (kNone: nobody voted).
inline u32 close(Poll& p, const Book& book) {
    if (!open(p)) return kNone;
    const u32 ballot = p.ballot - 1;
    u32 most = 0, tied = 0;
    for (u32 o = 0; o < book.options[ballot]; ++o) {
        const u32 n = votes(p, o);
        if (n > most) most = n, tied = 1;
        else if (n && n == most) ++tied;
    }
    u32 winner = kNone;
    if (most) {
        u64 mix = (static_cast<u64>(p.held) << 8 | ballot) * 0x9E3779B97F4A7C15ull;
        u32 pick = static_cast<u32>((mix >> 40) % tied);
        for (u32 o = 0; o < book.options[ballot] && winner == kNone; ++o)
            if (votes(p, o) == most && !pick--) winner = o;
    }
    p.decided = p.ballot;
    p.winner = winner == kNone ? 0 : winner + 1;
    p.ballot = 0;
    p.left = 0;
    return winner;
}

inline bool cancel(Poll& p) {
    if (!open(p)) return false;
    p.ballot = 0;
    p.left = 0;
    return true;
}

// Once per tick. True when the time ran out, or everyone voted and endWhenAll: close it then.
inline bool step(Poll& p, bool endWhenAll) {
    if (!open(p)) return false;
    if (p.left && !--p.left) return true;
    return endWhenAll && allVoted(p);
}

} // namespace voting
