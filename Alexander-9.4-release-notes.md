# Alexander 9.4

## The search of ShashChess 43

Alexander 9.4 gets the search changes of ShashChess 43. They correct how the Shashin zone of the root position is turned into search rules, no longer turn null move off for a sacrifice alone, and give the static analysis of the root to all the helper threads when a pawn is close to promotion. The classical evaluation, the handicap mode, the zone classifier, the UCI options and MCTS are as in 9.3.

- **Each side with its own style.** Shashin's styles belong to a side: the side that is better plays as Tal, the side that is worse as Petrosian. Up to 9.3 the zone of the root, computed for the side to move at the root, was used at every node of the tree, also where the opponent is to move. In 9.4 those nodes use the opponent's own view: the mirror image of the zone (Tal ↔ Petrosian, Capablanca-Tal ↔ Capablanca-Petrosian), with the two kings swapped in the king-safety flags.
- **Capablanca-Tal keeps its own type.** In this zone (win probability 51–75) none of the Capablanca, Tal or Petrosian rules apply, i.e. the search is the Stockfish one. In 9.3 the zone was always searched as Capablanca: the depth ratio used to remap it divided by the depth of the previous iteration, so from the second iteration on it was at least 1.
- **Total chaos keeps its own type** (the Stockfish search). In 9.3, for the same reason, it was always searched as Low Petrosian.
- **Capablanca-Petrosian is still searched as Low Petrosian**, as in 9.3. In ShashChess 43, keeping its own type solved fewer positions on all three test suites: in this zone (win probability 25–49) the defensive rules help.
- **Quiescence search.** When a capture is pruned by SEE, the best value of the node can now only rise, as in Stockfish. In 9.3, in the tactical cases (High Tal, the reactive zones Capablanca-Petrosian and Low Petrosian, or a king in danger outside a strategic position), it was set to min(alpha, futilityBase) and could drop below a value already found, corrupting the bound returned and stored in the hash table.
- **Null move: a sacrifice alone no longer turns it off.** When the static analysis of the root finds king danger, a pawn near promotion or a sacrifice, null move is turned off in the whole tree. In ShashChess 43, in game positions, the sacrifice alone was the main reason. In 9.4 only king danger and pawns near promotion turn null move off; the other uses of the sacrifice flag (LMR, small ProbCut, singular extensions) stay.
- **The helper threads use the static analysis of the root when a pawn is close to promotion.** The static analysis of the root (sacrifices, pawns near promotion, king danger, fortress, mobility) drives several search rules, null move among them. In 9.3 only one thread received it: the main thread when it searches alone, otherwise the last helper. In 9.4, when a pawn is on its 6th or 7th rank at the root, every helper thread receives it; otherwise only the last helper does, as in 9.3. The main thread, which drives time management, stays neutral as before. With one or two threads nothing changes; with "MCTS by Shashin" the threads keep the roles they had in 9.3.
- **Bench**: 3846081 nodes (9.3: 3905509).

## Experience

- **A position finds its experience whatever its halfmove clock.** The experience was stored under the transposition-table key, which from 14 halfmoves without a capture or a pawn move changes every 8 halfmoves. So the same position had separate entries for each group of the clock, and Show Experience, the Experience Book and the search only found the group of the current clock. Now the experience uses the plain position key. Entries saved with a clock below 14 are found as before; those saved with a clock of 14 or more are no longer found.
- **Moves that are not legal in the position are ignored.** An experience entry with an illegal move (another position with the same key, or a corrupt entry) could be the best one. The Experience Book picked it, discarded it and searched instead of playing a book move, and the search used its value as the experience of the position. Now only legal moves are considered, as Show Experience already did.

## Tests

The search changes were measured with ShashChess 43, which shares the search code; the details are in its release notes. In short, with ShashChess 43:
- on the 325 hard positions at 60 s with 4 threads, 222 positions solved in each of two runs, against 207 with the threads of 42.3 and 198 for Stockfish 19;
- in 1040 games at 25'+10" with 4 threads against Stockfish 19, 260 wins, 530 draws and 250 losses (+3.3 Elo [−4.7; +11.4]).

**Alexander itself was checked functionally:**
- the bench;
- the roles of the threads, with and without a pawn near promotion, with MCTS and with one thread;
- the two experience corrections, which failed with 9.3 and work with 9.4;
- the handicap mode, and MCTS with its info line.

Its results on test suites and in games have not been measured yet. With the classical evaluation the zones of a position can differ from those of ShashChess, so the effect of the changes can differ too.

## Thanks

Many thanks to Peter Martan for testing ShashChess 43 and for the report on the experience file, and to Intel Italia for the server on which ShashChess 43 was tested.
