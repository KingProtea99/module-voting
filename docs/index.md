# Voting

Players pick together: the next map, the game mode, or whether everyone is ready. You write the ballots as text; the module counts, closes the vote on time and breaks ties the same way on every machine.

- Version 0.1.1, engine 0.9.74 or later, requires the `sim` engine module
- State: `voting::Poll`, one per match
- Code: `sim/Voting.h` (rules), `sim/VoteSystem.cpp` (registered system), `view/VotingView.h` (screen), `editor/Demo.cpp` (demo in the editor)

## Adding

```
tools\module.ps1 add -Project <your project> voting
```

Copy `modules/voting/docs/examples/lobby.vote` to your project's `assets/vote/` and edit it.

## Writing ballots

```
@format vote 1

ballot map
  title Next map
  option harbor Harbor
  option school Old school
```

`option` takes a name and then what the screen shows (a strings key or the text). A ballot has 1 to 8 options, and there are at most 8 ballots. A ready check is a ballot with one option. A mistake is reported with its file and line, and there are then no ballots.

## Designer surface

```
kind Match
  use voting
    voteSeconds 20
order
  voting
```

| | Names |
|---|---|
| Events | `opened`, `voted`, `decided`, `nobody`. `from` picks a ballot (`map`) or a result (`map.school`), so a flow row can act on what won |
| Actions | `open` (with a ballot, amount = how many players), `cast` (with `ballot.option`, amount = player from 1), `close`, `cancel`, `drop` (amount = player) |
| One at a time | `open` does nothing while a vote is open: `close` or `cancel` it first |
| Settings | `voteSeconds`, `endWhenAll` |

## From code

```cpp
#include "voting/sim/VoteSystem.h"
// in your WorldState
MEALKIT_FIELD(voting::Poll, poll, {}, "Vote");

voting::begin(state.poll, files.book, ballot, playerBits, ticks);
voting::cast(state.poll, files.book, player, option);             // from the player's confirmed command
if (voting::step(state.poll, true)) start(voting::close(state.poll, files.book));
```

## The screen

`assets/ui/vote_window.ui` shows the options, the votes so far and the seconds left. Fill it with `voting::fill(vm, poll, files, localPlayer, ctx.strings)`. The `voting.cast` action's list index is the option; send it to the simulation as a command (`mealkit::sim::sendCommand`). The screen code takes the engine's strings, so include `mealkit/loc/Strings.h` there.

## Version history

- 0.1.2: the game text in Japanese, Chinese (Simplified and Traditional), Spanish, French, German and Brazilian Portuguese (machine translated)
- 0.1.1: opening a vote while one is open is refused (it used to start over and throw away the votes)
- 0.1.0: first version
