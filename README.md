# Introduction

![Alexander Logo](logo/Alexander.bmp)

Alexander is a free UCI chess engine derived from Stockfish family chess engines.
For the evaluation function, we utilize the collaboration between Leela Chess Zero and Stockfish, for which we express our sincere gratitude.
The goal is to apply Alexander Shashin theory exposed on the following book :
https://www.amazon.com/Best-Play-Method-Discovering-Strongest/dp/1936277468
to improve

- base engine strength
- engine's behaviour on the different positions types (requiring the corresponding algorithm) :
    - Tal
    - Capablanca
    - Petrosian
    - the mixed ones
       * Tal-Capablanca
       * Capablanca-Petrosian
       * Tal-Capablanca-Petrosian

Also during the search, to enhance it, we use both standard and Q/Self reinforcement learning.

## Terms of use

Shashchess is free, and distributed under the **GNU General Public License** (GPL). Essentially, this

means that you are free to do almost exactly what you want with the program, including distributing

it among your friends, making it available for download from your web site, selling it (either by

itself or as part of some bigger software package), or using it as the starting point for a software

project of your own.

The only real limitation is that whenever you distribute Alexander in some way, you must always

include the full source code, or a pointer to where the source code can be found. If you make any

changes to the source code, these changes must also be made available under the GPL.

For full details, read the copy of the GPL found in the file named _Copying.txt_.

## Files

This distribution of Alexander consists of the following files:

- Readme.md, the file you are currently reading.
- Copying.txt, a text file containing the GNU General Public License.
- src, a subdirectory containing the full source code, including a Makefile and the compilation
    scripts universal.bat (Windows, MSYS2/MinGW) and universal.sh (Linux), which build a single
    x86-64 executable that selects at runtime the best code for the CPU.

## Uci options

### Hash Memory

#### Hash

_Integer, Default: 16, Min: 1, Max: 131072 MB (64-bit) : 2048 MB (32-bit)_


The amount of memory to use for the hash during search, specified in MB (megabytes). This
number should be smaller than the amount of physical memory for your system.
A modern formula to determine it is the following:

_(T x S / 100) MB_
where
_T = the average move time (in seconds)
S = the average node speed of your hardware_
A traditional formula is the following:
_(N x F x T) / 512_
where
_N = logical threads number
F = clock single processor frequency (MB)
T = the average move time (in seconds)_

#### Clear Hash

Button to clear the Hash Memory.
If the Never Clear Hash option is enabled, this button doesn't do anything.

### Threads

_Integer, Default: 1, Min: 1, Max: 512_
The number of threads to use during the search. This number should be set to the number of cores
(physical+logical) in your CPU.

### Ponder (checkbox)

_Boolean, Default: True_
Also called "Permanent Brain" : whether or not the engine should analyze when it is the opponent's
turn.


Usually not on the configuration window.

### MultiPV

_Integer, Default: 1, Min: 1, Max: 500_
The number of alternate lines of analysis to display. Specify 1 to just get the best line. Asking for
more lines slows down the search.
Usually not on the configuration window.

### UCI_Chess960 (checkbox)

Whether or not Alexander should play using Chess 960 mode. Usually not on the configuration
window.

### Move overhead 

_Default 30, min 0, max 5000_
In ms, the default value seems to be the best on Linux systems, but must be increased for slow GUI like Fritz. In general, on Windows system it seems a good value to be 100.

### Slow mover

_Default 84, min 10, max 1000_
 "Time usage percent": how much the engine thinks on a move. Many engines seem to move faster and the engine is behind in time clock. With lower values it plays faster, with higher values slower - of course always within the time control.

### Handicap mode

#### UCI_LimitStrength

Activate the handicap mode and the related following options: in this case, the evaluation function is always the classical one.

#### UCI_Elo (CB only for chessbase products users)

_Default 2850, min 1350, max 2850_
UCI-protocol compliant version of Strength parameter.
A very refined handicap mode based on the four famous sovietic chess school levels:
Internally the UCI_Elo value will be converted to a Strength value according to the following table:

- _beginner: elo < 2000_
- _intermediate: 2000 <= elo < 2200_
- _advanced: 2200 <= elo < 2400_
- _expert: elo >= 2400_

Every school corresponds to a different evaluation function, more and more refined.
The UCI_Elo feature is controlled by the chess GUI, and usually doesn't appear in the configuration
window.

#### Handicapped Depth
The engine stop calculating when it joins the handicapped depth, based on the following table:

Elo range     | Handicapped Depth |
| ----------- | ----------------- |
| [0,1999]    | [1,6]             |
| [2000,2199] | [7,9]             |
| [2200,2399] | [10,12]           |
| [2400,3190] | [13,20]           |

#### Simulate human blunders
If enabled, the engine not only simulates the thought process of a player of a certain level but also the mistakes he can make. Without an avatar file, or with one without a blunder profile, these mistakes depend only on the Elo (*UCI_Elo*): they become more frequent the lower the player's Elo rating. This is the handicap mode implemented by Stockfish, but when combined with the previous options that simulate a player's thinking system, it truly approximates a "human avatar".

With an avatar file that has a blunder profile (see *Blunder profile of the avatar* under *Avatar File*), the mistakes are those of that player instead: as often as he makes them and of the same size, by the phase of the game and the Shashin zone of the position, as measured in his own games (*Errors* lines, chosen at the root); or, with the older *Blunders* lines, an error added to the evaluation whose size depends on the phase and the zone, and with *Handicapped Depth* the extra plies of the profile. So the avatar errs where and as much as the player, not as a generic player of his Elo. *UCI_LimitStrength* must be on too; with *Simulate human blunders* off the profile is not used and the avatar plays exactly as without it.

#### Avatar File
A file in .avt format with a player profile. You can edit this file containing the weights of Stockfish's classic evaluation terms, from 0 to 100, but with a private tool, we can generate these values to simulate a real player.
The private tool first analyzes the player's games and then generates his player card and avatar.
In this way, Alexander turns into the player's alter ego, simulating not only his playing strength but also his style:
no frustration for the OTB player who will not always lose. Once in a while, he will win, and most importantly, he will have an ideal sparring partner to improve.
The data sheet and our private NLG sw (Virtual trainer) will also allow him to understand his own mistakes verbally, simulating a live instructor!
Examples:

[Player card](examples/my_report.html)

[Avatar](examples/Avatar.avt)

##### Blunder profile of the avatar
The avatar file can also tell where, how often and how much its player errs. Two kinds of optional lines.

**Errors chosen at the root** (from this version):

```
Errors(<phase>,<zone>)=<inaccuracies>,<mistakes>,<blunders>,<zones>    phase: opening, middlegame, endgame; zone: Petrosian, Capablanca, Tal
```

For every phase and zone group, the errors of the player every 100 moves that lose one Shashin zone against the
best move (inaccuracies, `?!` in the card of the avatar analyzer), two (mistakes, `?`) and three or more
(blunders, `??`), together at most 100, and the zones that one of his blunders loses on average (3 to 12; 3 when
missing). With *UCI_LimitStrength* and *Simulate human blunders* on, the avatar errs as often and as much as the
player:

- before the search of a move played in a game (not an analysis: *go infinite*, *depth*, *nodes* or *mate*
  never err; nor the first four moves, which are theory), it draws whether the move may be an error, with the
  highest rate of the phase of the position;
- that search gives every legal move its score up to the depth a player of its Elo calculates (2 plies at
  1320 Elo, 6 from 2250, 8 from 2750: MultiPV on all of them, up to 64), what he saw; then it goes on only with
  the 8 moves that looked best there, the ones he would consider, to know what they really give (the GUI
  still gets the lines of the *MultiPV* option);
- after it, with the rate of the zone of the best move (so that each zone group errs at its own rate) and the
  shares of the three kinds, the move may be an error: a move that loses as many zones as the kind drawn (a
  blunder: as many as the player's on average), more often one that looked better at the player's depth, and a
  blunder only if it looked at most 30 points of win probability worse there than the move that looked best.
  When no move gives the kind drawn, the nearest kind that has one; when no move loses a zone, no error.

The evaluation gets no noise, and without these lines the search is the one of Alexander 10 (same bench). The
zones are those of the analyzer: the win probability of the WDL model, (win + draw / 2), Petrosian up to 24, Tal
above 75. The private tool calibrates the rates on the errors of the player in his games (his rates, less the
errors the avatar makes by itself, checked by making it play). When it reads them, the engine writes
`info string Avatar blunder profile loaded: the errors of the player, chosen at the root (used with Simulate human blunders)`.

For example, a player of 2300 Elo who errs most in the middlegame (one line per cell):

```
Errors(opening,Capablanca)=5.1,0.4,0.3,4.0
Errors(middlegame,Capablanca)=8.6,1.9,3.5,4.4
Errors(endgame,Capablanca)=4.2,1.0,1.6,4.6
```

**Errors added to the evaluation** (from Alexander 9.4), values from 0 to 100:

```
Blunders(<phase>,<zone>)=<centipawns>     phase: opening, middlegame, endgame; zone: Petrosian, Capablanca, Tal
Blunders(depth)=<plies>
```

With *UCI_LimitStrength* and *Simulate human blunders* on, every evaluation of a position gets a normal error
whose standard deviation is the value of its cell (larger in complex positions), in place of the errors computed
from the Elo. The phase is the Smirnov index material² / (3 × (plies + 1)) (pawn 1, knight and bishop 3, rook 5,
queen 9): opening from 40, middlegame from 10, endgame below 10. The zone comes from the win probability of the
side to move: Petrosian up to 24, Tal above 75, Capablanca between. *Blunders(depth)* adds plies to the Handicapped
Depth, since the strength then comes from these errors. The search absorbs most of these errors: with long times
per move the avatar errs less than the player, and the *Errors* lines take their place (with both, the *Errors*
lines are used). The private tool calibrates the values on the errors of the player in his games. An avatar file
without these lines plays exactly as before, and the versions of Alexander without the profile ignore the lines.
When it reads a profile, the engine writes
`info string Avatar blunder profile loaded (used with Simulate human blunders)`.

For example, the profile of a club player of 1858 Elo, calibrated on 127 classical games, who errs more than the
engine of his Elo in the middlegame and when he is better in the opening (the other cells at 0, no extra plies):

```
Blunders(opening,Tal)=60
Blunders(middlegame,Petrosian)=29
Blunders(middlegame,Capablanca)=18
Blunders(middlegame,Tal)=28
Blunders(depth)=0
```

### Chess School
A string, default `base`: the **chess school** the evaluation thinks with. `base` is the base ontology,
i.e. the classical evaluation exactly as it is (same bench, same speed). Otherwise the path of a file in
`.ont` format that specialises or extends the base ontology.

The generic part of the classical evaluation (its concepts, their weights, the constants of the code
and the principles) is described as an **ontology**: a tree of concepts (Evaluation > Pieces >
MinorPieces > Knights ...). A school, written by a chess master together with a programmer, can

- re-weight the concepts (`weight Mobility = 110 105`, percent in the middlegame and in the endgame),
- change the constants of the evaluation (`param RookOnOpenFile[open] = 55 30`),
- add its own concepts and up to hundreds of **principles**: declarative rules "when <condition on the
  position> then <score>, and say it this way", for example

  ```
  principle CAPA-004
    name    "Rook on the seventh rank"
    concept Rooks
    when    rooks_on_seventh(us) >= 1
    scale   rooks_on_seventh(us)
    score   20 35
    say     "{Side} controls the seventh rank ({where}): the enemy pawns and king are tied down."
  end
  ```

- relate its concepts: a concept *holds* (is realised) for a side under a condition, and concepts are
  linked by `is_a`, `part_of`, `requires` (a precondition of their principles), `favours`, `opposes` or any
  named relation,
- make its principles defeasible, as a master's knowledge is: exceptions (`except`), alternatives in a
  `group` where the one with the highest `priority` prevails, principles that `override` others,
  principles that `require` another principle or concept,
- extend another school (`extends "Capablanca.ont"`), so that the knowledge is layered: base, a national
  school, a player, a period of his career.

A school always **extends** the base ontology and never overwrites it: every school starts from a fresh
copy of the base (even without `extends`), adds concepts, relations and principles, and can only
specialise what the base has (weights, constant values, verbal forms); it cannot remove base concepts or
relations, nor change their taxonomy. The base itself is never modified: `base` restores exactly the
original evaluation. On loading, an `info string` says what was kept, added and specialised.

The object model (metamodel) of the ontology is drawn in
[doc/ChessSchoolOntologyClassDiagram.svg](doc/ChessSchoolOntologyClassDiagram.svg).

So an avatar of a player does not only play like him: with `eval` it also **thinks** like him, and the
trace puts the static analysis (depth 0) into the words of his school (see
[The school's view](#the-schools-view)). The school multiplies the weights of the *Avatar File*, which
can weight all the principles with `School(mg)` and `School(eg)`.

The UCI command `ontology` prints the active ontology in `.ont` format; with `base` it is the base ontology,
with every concept, constant and the vocabulary of the facts the principles can use
([examples/base.ont](examples/base.ont)). Errors in a file are reported as
`info string Chess School: <file>:<line>: <message>` and the faulty directive is skipped; if a file of the
chain cannot be read, the base ontology stays active. Change school before a game (then `ucinewgame`),
not during a search.

Examples: [Capablanca.ont](examples/Capablanca.ont) (an illustrative sample of 15 principles, a template
for a master's formalisation) and [Capablanca-Endgame.ont](examples/Capablanca-Endgame.ont) (a school that
extends it). The format and the workflow from the master's words to the file are in
[doc/ChessSchoolOntology.md](doc/ChessSchoolOntology.md).


### Sygyzy End Game table bases

Download at [http://olympuschess.com/egtb/sbases](http://olympuschess.com/egtb/sbases) (by Ronald De Man)

#### SyzygyPath

The path to the Syzygy endgame tablebases.this defines an absolute path on your computer to the
tablebase files, also on multiple paths separated with a semicolon (;) character (Windows), the colon
(:) character (OS X and Windows) character.
The folder(s) containing the Syzygy EGTB files. If multiple folders are used, separate them by the ;
(semicolon) character.

#### SygyzyProbeDepth

_Integer, Default: 1, Min: 1, Max: 100_
The probing tablebases depth (always the root position).
If you don't have a SSD HD,you have to set it to maximize the depth and kn/s in infinite analysis
and during a time equals to the double of that corresponding to half RAM size.
Choice a test position with a few pieces on the board (from 7 to 12). For example:

- Fen: _8/5r2/R7/8/1p5k/p3P3/4K3/8 w -- 0 1_ Solution : Ra4 (=)
- Fen: _1R6/7k/1P5p/5p2/3K2p1/1r3P1P/8 b - - 1 1_ Solution: 1...h5 !! (=)

#### Syzygy50MoveRule
    
Disable to let fifty-move rule draws detected by Syzygy tablebase probes count
as wins or losses. This is useful for ICCF correspondence games.
	
#### SygyzyProbeLimit

_Integer, Default: 6, Min: 0, Max: 6_
How many pieces need to be on the board before Alexander begins probing (even at the root).
Current default, obviously, is for 6-man.

### Advanced Chess Analyzer

Advanced analysis options, highly recommended for CC play

#### Full depth threads

_Integer, Default: 0, Min: 0, Max: 512_
The number of settled threads to use for a full depth brute force search. 
If the number is greater than threads number, all threads are for full depth brute force search.

### MonteCarlo Tree Search section (experimental: thanks to original Stephan Nicolet work)

Alexander can search with a Monte-Carlo Tree Search whose leaves are evaluated by its own alpha-beta search, so the tree and the alpha-beta threads share transposition table and histories.
Two modes are available, both under the Shashin conditions described below:

- **pure MCTS** (MCTSThreads >= Threads): every thread, the main one included, searches the same tree and the move played is the one chosen by the tree;
- **hybrid** (MCTSThreads < Threads): the main thread searches with alpha-beta and plays its move; the first MCTSThreads helper threads search the tree and cooperate through the shared transposition table and histories.

When the conditions do not hold, every thread searches with alpha-beta as usual. With "MCTS by Shashin" off, nothing of this section is used and the search is the standard one.

At the start of every search an "info string" line tells whether MCTS was started ("MCTS started", with the mode and the number of MCTS threads) or not ("MCTS not started", with the reason).

**Suggested settings.** In tests made with ShashChess, which shares this MCTS code, on positions of the Petrosian zone, from 5 to 30 seconds per position, the hybrid mode solved more positions than alpha-beta alone, also with MultiPV 3, and more than the previous MCTS, while pure MCTS on a single thread was not stronger than alpha-beta. So the hybrid mode is the suggested one, with more threads than MCTS threads: for instance Threads = 3 and MCTSThreads = 1. With the default values (Threads = 1, MCTSThreads = 1) the search is pure MCTS on a single thread. MCTS Explore was tested only with pure MCTS on a single thread, where it solved fewer positions. The test results are in the release notes of ShashChess 42.3 and Alexander 9.3.

How the tree works:

- a move of a node starts as a leaf, valued by a shallow alpha-beta search; the values of the moves of a node also give its policy (softmax);
- a visited leaf is first searched deeper by alpha-beta, one ply per visit, then expanded (see "MCTS Multi Strategy");
- the moves are selected with the PUCT formula; the value of a move mixes the minimax value of its subtree with the mean of the values backed up through it;
- mates, tablebase results and stalemates are proven and propagated up the tree (MCTS-Solver);
- the tree is kept from one move to the next and cleared with a new game. It may take as much memory as the Hash option (64 MB at least), in addition to the hash table. When it is full, the leaves are only searched deeper.

In pure MCTS mode the "depth" sent to the GUI is the mean, over the visits, of the plies in the tree plus the depth of the leaf search, and "seldepth" is the deepest ply reached. After "go infinite" and "stop", the statistics of the root moves (win percentage, policy, visits) are printed as "info string" lines.

#### MCTS by Shashin

_Boolean, Default: False_ If activated, thanks to Shashin theory, the engine will use the MonteCarlo Tree Search for Petrosian high, high middle and middle positions, in the manner specified by the following parameters. The idea is to exploit Lc0 best results in those positions types, because Lc0 uses mcts in the search.
MCTS is never used with 7 pieces or less, when a draw by repetition or by the fifty moves rule is near, or when the game is decided (an evaluation over five pawns, or after move 75).
With MultiPV greater than 1 only the hybrid mode is used, where the main thread searches the lines with alpha-beta: with pure MCTS settings the search is then the usual alpha-beta one, because the tree would only report the lines without searching them.

#### MCTSThreads

_Integer, Default: 1, Min: 1, Max: 512_
How many threads search with MCTS when the Shashin conditions hold. The main thread can be one of them: it depends on this number compared with Threads.

- **MCTSThreads >= Threads: pure MCTS.** Every thread, the main one included, searches with MCTS and the move played is the one chosen by the tree. For example, Threads = 1 and MCTSThreads = 1 (the defaults) is a single thread pure MCTS search; Threads = 8 and MCTSThreads = 8 is a pure MCTS search with eight threads.
- **MCTSThreads < Threads: hybrid.** The main thread searches with alpha-beta and plays its move; the helper threads from 1 to MCTSThreads search with MCTS, the remaining helpers with alpha-beta. For example, Threads = 8 and MCTSThreads = 3: the main thread and four helpers in alpha-beta, three helpers in MCTS.

#### MCTS Multi Strategy 

_Integer, Default: 20, Min: 0, Max: 100_ 
The percentage of expansions among the visits of a leaf of the tree: a leaf is first searched deeper by alpha-beta, one ply per visit, and then expanded. With 100 every visit expands the tree (many nodes with shallow evaluations), with 0 only the root is expanded (few nodes with deep evaluations).

#### MCTS Multi MinVisits

_Integer, Default: 5, Min: 0, Max: 1000_
The minimum number of visits given to every move of the root, whatever its prior, with any number of threads.

#### MCTS Explore

_Boolean, Default: False_ If activated, mcts is also performed for highly Tal type positions and Capablanca and Petrosian type positions.

### Live Book section (thanks to Eman's author Khalid Omar for windows builds)

#### LiveBook Proxy Url
_String, Default: "" (empty string)_  
The proxy URL to use for the live book. If empty, no proxy is used. The proxy should use the ChessDB REST API format.

#### LiveBook Proxy Diversity
_Boolean, Default: False_  
If enabled, the engine will play a random (best) move by the proxy (query and not querybest action).

#### LiveBook Lichess Token
_String, Default: "" (empty string)_  
Personal API token of a Lichess account. Since March 2026 the Lichess opening explorer (`explorer.lichess.org`) only answers authenticated requests, so this token is required by **LiveBook Lichess Games**, **LiveBook Lichess Masters** and **LiveBook Lichess Player**. Create it at https://lichess.org/account/oauth/token without selecting any scope: a token without scopes can only read public data. The Lichess Tablebase does not need it. If the token is missing or refused, the engine prints an `info string` and disables these live books until the LiveBook options are changed.

#### LiveBook Timeout
_Integer, Default: 5000, Min: 100, Max: 60000_  
Maximum duration in milliseconds of a live book or online tablebase request (the lookup is done on the engine's clock). With a clock (or `go movetime`) a request also never takes more than half of the optimum time for the move, and the live books are not queried if less than 100 ms would be left for the request, so that a slow server cannot make the engine lose on time. After a network or server error the live book is paused for 30 seconds, after a rate limit (HTTP 429) for 60 seconds.

#### LiveBook Lichess Games
_Boolean, Default: False_  
If enabled, the engine will use the Lichess live book by querying the Lichess API to access the game database available on the site. This option allows the engine to access a wide range of games played on Lichess to enhance its move choices. Requires **LiveBook Lichess Token**.  
Only the games of the players in the rating band of the engine are used. The engine Elo is **UCI_Elo** / **ELO_CB** when **UCI_LimitStrength** / **LimitStrength_CB** is enabled, otherwise the engine maximum (3190):
- **Beginner** (up to 1999): Lichess players rated 1200-1999
- **Intermediate** (2000-2199): Lichess players rated 2000-2199
- **Advanced** (2200-2399): Lichess players rated 2200-2499 (Lichess has no 2400 group)
- **Expert** (2400-3190): Lichess players rated 2500 and more

#### LiveBook Lichess Masters
_Boolean, Default: False_  
If enabled, the engine will use the Lichess live book specifically for masters' games. This allows the engine to analyze games played at a high level and utilize the best moves made by master-level players. Requires **LiveBook Lichess Token**.

#### LiveBook Lichess Player
_String, Default: "" (empty string)_  
The Lichess player name to use for the live book. If left empty, the engine will not query for the specific player's game data. This option is useful for studying or adapting the engine to a particular player's style. Requires **LiveBook Lichess Token**.

#### LiveBook Lichess Player Color
_String, Default: "White"_  
Specifies the color the engine will play as in the Lichess live book for the specified player.
- **"White"**: The engine considers the games played by the specified player as White. When it's Black's turn, the move that performed best against the player will be chosen.
- **"Black"**: The engine considers the games played by the specified player as Black. When it's White's turn, the move that performed best against the player will be chosen.
- **"Both"**: The engine will always pretend to be the player, regardless of color, and choose the best-performing moves for the specified player.

#### LiveBook ChessDB
_Boolean, Default: False_  
If enabled, the engine will use the ChessDB live book by querying the ChessDB API.

#### LiveBook Depth
_Integer, Default: 255, Min: 1, Max: 255_  
Specifies the depth to reach using the live book in plies. The depth determines how many half-moves the engine will consider from the current position.

#### LiveBook Width
_Integer, Default: 1, Min: 1, Max: 20_  
The opening live books (Proxy, ChessDB, Lichess Player, Lichess Games, Lichess Masters) choose the move at random, with the same probability, among the best move and at most **LiveBook Width** - 1 moves equivalent to it, as **Book N Width** does for the CTG/BIN books. With 1 (default) the best move is always played. Equivalent moves:
- **ChessDB**: the moves ranked best (`!`, rank 2) by ChessDB, i.e. a few centipawns from the best one at most. The order is the ChessDB score.
- **Lichess Player, Games and Masters**: the moves whose success rate (wins + draws / 2 for the side to move, the win probability of the Shashin zones) is in the same Shashin zone as the best move and that, as for the BIN books, have been played in at least 0.5% of the games. The order is the number of wins, then of draws.
- **Proxy**: the proxy answers a single move (see **LiveBook Proxy Diversity**).

The online tablebases always play the best move. The live books, as the CTG/BIN books, are not used with `go infinite`, `go mate`, `go depth` and `go nodes`; they are used when pondering, so that on a ponderhit the book move is played at once.

#### ChessDB Tablebase
_Boolean, Default: False_  
If enabled, allows the engine to query the ChessDB API for Tablebase data, up to 7 pieces. This provides perfect endgame knowledge for positions with up to 7 pieces. The online tablebases are used only if the Syzygy tablebases cannot probe the position (missing files, **SyzygyProbeLimit** lower than the number of pieces, castling rights); with at most 7 pieces the opening live books are never used.

#### Lichess Tablebase
_Boolean, Default: False_  
If enabled, allows the engine to query the Lichess API for Tablebase data, up to 7 pieces. This option also provides perfect endgame knowledge for positions with up to 7 pieces. As for **ChessDB Tablebase**, it is used only if the Syzygy tablebases cannot probe the position.

#### ChessDB Contribute
_Boolean, Default: False_  
If enabled, allows the engine to store a move in the queue of ChessDb to be analyzed.

### Full depth threads

_Default 0, min 0, max 512_ The number of threads doing a full depth analysis (brute force). Useful in analysis of particular hard positions to limit the strong pruning's drawbacks. 

### Anti Dancing Analysis
_Boolean, Default: False_
Solves one of the most annoying issues when analyzing with modern chess engines: the tendency to "dance" with pieces (repeating the position once or twice) before executing the actual winning plan. Engines normally do this to push the search horizon further or to burn the opponent's clock in practical play, resulting in unnecessarily long, confusing, and unreadable Principal Variations (PVs).
When this option is set to True, ShashChess will strictly forbid any position repetition when it considers itself to be winning. The engine is forced to immediately discard repetitive maneuvers (scoring them as a draw) and must compute the most direct, linear, and human-readable path to convert the advantage.

Usage Recommendations:
Deep Analysis (ON): Highly recommended when analyzing games, studying openings, or trying to understand the core strategic plan of a position without useless tactical noise.
Match Play & Tournaments (OFF): Must be disabled during actual games or engine-vs-engine matches. In some specific scenarios (like pawn endgames), triangulating to lose a tempo via repetition is mathematically the only way to win. If enabled during a game, the engine might throw away a win to avoid the repetition penalty.

### Variety  (checkbox)

Default is Off: no variety. The other values are "Standard" (no elo loss: randomicity in Capablanca zone) and Psychological (randomicity in Caos zones max).

### Concurrent Experience

_Boolean, Default: False_ 
Set this option to true when running under CuteChess and you experiences problems with concurrency > 1
When this option is true, the saved experience file name will be modified to something like experience-64a4c665c57504a4.bin
(64a4c665c57504a4 is random). Each concurrent instance of BrainLearn will have its own experience file name, however, all the concurrent instances will read "experience.exp" at start up.

### Persisted learning (checkbox)

Default is Off: no learning algorithm. The other values are "Standard" and "Self", this last to activate the [Q-learning](https://youtu.be/qhRNvCVVJaA?list=PLZbbT5o_s2xoWNVdDudn51XM8lOuZ_Njv), optimized for self play. Some GUIs don't write the experience file in some game's modes because the uci protocol is differently implemented

The persisted learning is based on a collection of one or more positions stored with the following format (similar to in memory Stockfish Transposition Table):

- _best move_
- _board signature (hash key)_
- _best move depth_
- _best move score_
- _best move performance_ , a new parameter you can calculate with any learning application supporting this specification. An example is the private one, kernel of SaaS part of [Alpha-Chess](http://www.alpha-chess.com) AI portal. The idea is to update it based on pattern recognition concept. In the portal, you can also exploit the reports of another NLG (virtual trainer) application and buy the products in the digishop based on all this. This open-source part has the performance default, based on score and depth. You can align the performance by uci token quickresetexp. Clearly, even if already strong, this private learning algorithm is a lot stronger as demostrate here: [Graphical result](https://github.com/amchess/BrainLearn/tree/master/tests/6-5.jpg) The perfomance, in this case, is updated based on the latest Stockfish wdl model (score and material).

This file is loaded in an hashtable at the engine load and saved when the engine receives the quit or ucinewgame uci command, and when a game is decided (see below).
Persisted learning (Off included) and Experience Book can be changed without restarting the engine: when the experience file has to be reloaded, what was learned so far is saved first (unless Read only learning is on). Leaving Self in the middle of a game, what was learned in that game is saved as at the end of the game.
When a search finds the game decided (more than 5 pawns, a mate, fewer than 5 pieces or beyond move 75), the experience is saved and learning pauses, for that game only: it resumes with ucinewgame or as soon as a `position` command does not continue that game (a new game, another position to analyse). The bench and speedtest commands neither use nor change the experience.
When BrainLearn starts a new game or when we have max 8 pieces on the chessboard, the learning is activated and the hash table updated each time the engine has a best score
at a depth >= 4 PLIES, according to Stockfish aspiration window.

At the engine loading, there is an automatic merge to experience.exp files, if we put the other ones, based on the following convention:

&lt;fileType&gt;&lt;qualityIndex&gt;.exp

where

- _fileType=experience_
- _qualityIndex_ , an integer, incrementally from 0 on based on the file&#39;s quality assigned by the user (0 best quality and so on)

N.B.

Because of disk access, to be effective, the learning must be made at no bullet time controls (less than 5 minutes/game).

**Note on Architecture Support for Reinforcement Learning**  
The reinforcement learning feature (experience file) is supported on 64-bit little-endian architectures. The following 64-bit non-little-endian architectures are relatively rare and specialized:
- **IBM z/Architecture** (mainframe systems)
- **POWER** (PowerPC 64-bit, used in IBM servers)
- **SPARC** (historically used in enterprise servers)

These big-endian architectures are not currently supported. The experience file format uses native little-endian byte ordering, which is compatible with:
- x86-64 (Intel/AMD processors)
- ARM64 (Apple Silicon, modern smartphones and tablets)
- RISC-V (in little-endian mode)
- All other mainstream 64-bit little-endian platforms

If you're using one of the specialized big-endian architectures, you may need to convert the experience files or disable the reinforcement learning feature.

### Read only learning

_Boolean, Default: False_ 
If activated, the learning file is only read.

### Experience Book

_Boolean, Default: False_ 
If activated, the engine will use the experience file as the book. In choosing the move to play, the engine will be based first on maximum depth, then on win probability and finally on the engine's internal score; the move is played only if its depth is at least Experience Book Min Depth and its win probability at least 50%. The UCI token “showexp” allows the book to display moves on a given position, the Show Experience button shows them in the GUI.

### Experience Book Max Moves

_Integer, Default: 100, Min: 1, Max: 100_
The maximum number of moves the engine chooses from the experience book

### Experience Book Min Depth

_Integer, Default: 4, Min: 1, Max: 255_
The min depth for the experience book

### Show Experience

_Button_
Shows the experience of the current position (the one of the last `position` command) as `info string` lines: the experience file and the number of entries in memory, then the moves in the order of the Experience Book (depth, then win probability, then score), each with its depth, its value (internal units, as in the experience file; in brackets the score in centipawns or mate, as in the analysis) and its win probability. A move of the game in progress that was never searched is shown as "played, not searched": it is not saved. The experience is in memory only if Persisted learning is not Off or Experience Book is enabled.
Arena and Shredder show the info strings in their engine window. The ChessBase GUIs do not show them: set **Debug Log File** and read them in the log. The console command `showexp` shows the same data.

### Shashin section

_Default: no option settled_
The engine will determine dynamically the position's type starting from a "Capablanca/default
positions".
If one or more (mixed algorithms/positions types at the boundaries) of the seven following options
are settled, it will force the initial position/algorithm understanding
If, in the wdl model, we define wdl_w=Win percentage, wdl_d=Drawn percentage and Win probability=(2*wdl_w+wdl_d)/10, 
we have the following mapping:

| **WDL Range (W, D, L)**       | **Shashin Position’s Type**          | **Win Probability Range** | **Informator Symbols**| **Description**                                             |
|-------------------------------|--------------------------------------|---------------------------|-----------------------|-------------------------------------------------------------|
| [0, 3], [0, 4], [96, 100]    | High Petrosian                       | [0, 5]                  | -+                     | Winning: a decisive disadvantage, with the position clearly leading to victory.      |
| [4, 6], [5, 8], [89, 95]     | High-Middle Petrosian                | [6, 10]                 | -+ \ -/+               | Decisive disadvantage: dominant position and likely winning.                      |
| [7, 9], [9, 12], [80, 87]    | Middle Petrosian                     | [11, 15]                 | -/+                    | Clear disadvantage: a substantial positional advantage, but a win is not yet inevitable.                          |
| [10, 12], [13, 16], [73, 79]  | Middle-Low Petrosian                 | [16, 20]                 | -/+ \ =/+              | Significant disadvantage: strong edge                   |
| [13, 15], [17, 39], [66, 71]  | Low Petrosian                        | [21, 24]                 | =/+                    | Slight disadvantage with a positional edge, but no immediate threats.              |
| [0, 30], [40, 99], [31, 64]  | Chaos: Capablanca-Petrosian          | [25, 49]                 | ↓                      | Opponent pressure and initiative: defensive position.        |
| [0, 0], [100, 100], [0, 0]    | Capablanca                           | [50, 50]                 | =                      | Equal position. Both sides are evenly matched, with no evident advantage.           |
| [30, 64], [40, 99], [0, 30]  | Chaos: Capablanca-Tal                | [51, 75]                 | ↑                      | Initiative: playing dictation with active moves and forcing ideas.                     |
| [65, 71], [17, 39], [13, 15]   | Low Tal                              | [76, 79]                 | +/=                    | Slight advantage: a minor positional edge, but it’s not significant.                    |
| [72, 78], [13, 16], [10, 12]  | Middle-Low Tal                       | [80, 84]                 | +/= \ +/-              |  Slightly better, tending toward a clear advantage. The advantage is growing, but the position is still not decisive.            |
| [79, 87], [9, 12], [7, 9]    | Middle Tal                           | [85, 89]                 | +/-                    | Clear advantage: a significant edge, but still with defensive chances.                          |
| [88, 95], [5, 8], [4, 6]      | High-Middle Tal                      | [90, 94]                 | +/- \ +-               | Dominant position, almost decisive, not quite winning yet, but trending toward victory.                           |
| [96, 100], [0, 4], [0, 3]    | High Tal                             | [95, 100]                | +-                     | Winning: a decisive advantage, with victory nearly assured.   |
| In particular, [33, 33], [33, 33], [33, 33]                   | Chaos: Capablanca-Petrosian-Tal | (Unclassified)                   | ∞                      | Total chaos: unclear position, dynamically balanced, with no clear advantage for either side and no clear positional trends.                       |

N.B.
The wdl model also takes into account the history of the position at which a move has been calculated.
So, it's more effective than the cp. 

#### Tal

Attack position/algorithm

#### Capablanca

Strategical algorithm (for quiescent positions)

#### Petrosian

Defense position/algorithm (the "reversed colors" Tal)

## Acknowledgments

- Kozlov Sergey Aleksandrovitsch for his very interesting patch and code on Sugar engine
- Omar Khalid for his great experience in microsoft c/cpp programming environment
- Alexei Chernakoff for his pretious suggestions about the android version and its contribution to it
- Dariusz Domagala for the Mac version
- The BrainFish, McBrain, CorChess, CiChess and Crystal authors for their very interesting derivative
- Obviously, the chess theorician Alexander Shashin, whithout whom I wouldn't had the idea of this engine

Stockfish community

## Alexander team
- engine owner and main developer: ICCF IM Andrea Manzo (https://www.iccf.com/player?id=241224)
- IM Yohan Benitah for his professional chess understanding and help in testing against neural networks 
- official tester: ICCF CCE and CCM Maurizio Platino (https://www.iccf.com/player?id=241094)
- official tester: Maurizio Colbacchini, FSI 1N
- official tester and concept analyst: ICCF GM Fabio Finocchiaro (https://www.iccf.com/player?id=240090), 2012 ICCF world champion 
- official tester Dennis Marvin (NDL) (overall the online learning)
- tester and concept analyst: ICCF GM Matjas Pirs (https://www.iccf.com/player?id=480232), for his great experience and tests on positions analysis in different game's phases



Sorry If I forgot someone.

<h1 align="center">Stockfish</h1>

## Overview

[![Build Status](https://travis-ci.org/official-stockfish/Stockfish.svg?branch=master)](https://travis-ci.org/official-stockfish/Stockfish)
[![Build Status](https://ci.appveyor.com/api/projects/status/github/official-stockfish/Stockfish?branch=master&svg=true)](https://ci.appveyor.com/project/mcostalba/stockfish/branch/master)

[Stockfish](https://stockfishchess.org) is a free, powerful UCI chess engine
derived from Glaurung 2.1. Stockfish is not a complete chess program and requires a
UCI-compatible graphical user interface (GUI) (e.g. XBoard with PolyGlot, Scid,
Cute Chess, eboard, Arena, Sigma Chess, Shredder, Chess Partner or Fritz) in order
to be used comfortably. Read the documentation for your GUI of choice for information
about how to use Stockfish with it.

The Stockfish engine features the classical evaluation based on handcrafted terms. 
The classical evaluation runs efficiently on almost all CPU architectures.


## Files

This distribution of Stockfish consists of the following files:

  * Readme.md, the file you are currently reading.

  * Copying.txt, a text file containing the GNU General Public License version 3.

  * src, a subdirectory containing the full source code, including a Makefile
    that can be used to compile Stockfish on Unix-like systems.

## UCI options

Currently, Stockfish has the following UCI options:

  * #### Threads
    The number of CPU threads used for searching a position. For best performance, set
    this equal to the number of CPU cores available.

  * #### Hash
    The size of the hash table in MB. It is recommended to set Hash after setting Threads.

  * #### Ponder
    Let Stockfish ponder its next move while the opponent is thinking.

  * #### MultiPV
    Output the N best lines (principal variations, PVs) when searching.
    Leave at 1 for best performance.

  * #### UCI_AnalyseMode
    An option handled by your GUI.

  * #### UCI_Chess960
    An option handled by your GUI. If true, Stockfish will play Chess960.

  * #### UCI_ShowWDL
    If enabled, show approximate WDL statistics as part of the engine output.
    These WDL numbers model expected game outcomes for a given evaluation and
    game ply for engine self-play at fishtest LTC conditions (60+0.6s per game).

  * #### UCI_LimitStrength
    Enable weaker play aiming for an Elo rating as set by UCI_Elo. This option overrides Skill Level.

  * #### UCI_Elo
    If enabled by UCI_LimitStrength, aim for an engine strength of the given Elo.
    This Elo rating has been calibrated at a time control of 60s+0.6s and anchored to CCRL 40/4.

  * #### Skill Level
    Lower the Skill Level in order to make Stockfish play weaker (see also UCI_LimitStrength).
    Internally, MultiPV is enabled, and with a certain probability depending on the Skill Level a
    weaker move will be played.

  * #### SyzygyPath
    Path to the folders/directories storing the Syzygy tablebase files. Multiple
    directories are to be separated by ";" on Windows and by ":" on Unix-based
    operating systems. Do not use spaces around the ";" or ":".

    Example: `C:\tablebases\wdl345;C:\tablebases\wdl6;D:\tablebases\dtz345;D:\tablebases\dtz6`

    It is recommended to store .rtbw files on an SSD. There is no loss in storing
    the .rtbz files on a regular HD. It is recommended to verify all md5 checksums
    of the downloaded tablebase files (`md5sum -c checksum.md5`) as corruption will
    lead to engine crashes.

  * #### SyzygyProbeDepth
    Minimum remaining search depth for which a position is probed. Set this option
    to a higher value to probe less agressively if you experience too much slowdown
    (in terms of nps) due to TB probing.

  * #### Syzygy50MoveRule
    Disable to let fifty-move rule draws detected by Syzygy tablebase probes count
    as wins or losses. This is useful for ICCF correspondence games.

  * #### SyzygyProbeLimit
    Limit Syzygy tablebase probing to positions with at most this many pieces left
    (including kings and pawns).

  * #### Move Overhead
    Assume a time delay of x ms due to network and GUI overheads. This is useful to
    avoid losses on time in those cases.

  * #### Slow Mover
    Lower values will make Stockfish take less time in games, higher values will
    make it think longer.

  * ####  Minimum Thinking Time (old Stockfish option restored)
	Search for at least x ms per move.
	
  * #### nodestime
    Tells the engine to use nodes searched instead of wall time to account for
    elapsed time. Useful for engine testing.

  * #### Clear Hash
    Clear the hash table.

  * #### Debug Log File
    Write all communication to and from the engine into a text file.

## A note on classical evaluation

It assigns a value to a position that is used in alpha-beta (PVS) search
to find the best move. The classical evaluation computes this value as a function
of various chess concepts, handcrafted by experts, tested and tuned using fishtest.

In Alexander these concepts form an ontology (see *Chess School*): the algorithms that recognise the
features of a position are the detailed part and never change, while the concepts, their weights, the
constants and the principles are the generic part, which a chess school can specialise and extend.

# Trace (eval command) infos

The UCI command `eval` prints the static analysis of the current position. From Alexander 9 the
output has two parts, in this order:

1. **The Master's Verdict**: the position explained in plain language, for the player
   (see [The Master's Verdict](#the-masters-verdict)).
2. **Technical parameters and details**: the data the verdict is built from, after the separator

   ```
   ################################################################
   ####            TECHNICAL PARAMETERS AND DETAILS            ####
   ####   (data behind the verdict above, for deeper study)    ####
   ################################################################
   ```

   It is the trace of the previous versions (the modules of the [Metrics Table](#metrics-table),
   printed unchanged) with new blocks: the advanced modules of each element, the detailed
   evaluation matrix and the counterfactual analysis (plans). See
   [Technical parameters and details](#technical-parameters-and-details).

**It is a static analysis.** `eval` does not search. Every value comes from the static (classical)
evaluation; the "what if" probes (a move, a trade, a pass) are resolved only by a small quiescence
search (captures that do not lose material, evasions when in check). A static analysis has a meaning
only in a **quiescent** position, so `eval` first checks it (see [Quiescence](#quiescence)) and
produces the analysis only if the position is quiescent. The plan of the verdict can still differ
from the best move found by a search (`go`).

**Strength and content.** With `UCI_LimitStrength` (or `LimitStrength_CB`) the engine evaluates
only what a player of the chosen Elo takes into account (Handicap mode), and the trace shows only
those terms: pawn structure and passed pawns from 2000 Elo, Winnable (initiative) from 2200,
material imbalances from 2400. Without the limit every term is evaluated.

**In check.** A position in check is not quiescent: `eval` prints only the quiescence block (up to
Alexander 9.4 a traced analysis marked as indicative was printed; up to 8.2 the single line
`Final evaluation: none (in check)`).

**Units and point of view.** Centipawns on the UCI scale (`cp`), from White's point of view unless
a line says otherwise. The verdict is addressed to the side to move ("you", "your").

## Quiescence

Static analysis (the evaluation, the Master's Verdict, the school's view, the technical modules)
describes a position correctly only if nothing is pending on the board. `eval` therefore first decides
whether the position is **quiescent**:

> A position is quiescent when the side to move has a legal move and is not in check, the side to move
> has no **tactic**, and the opponent has no **threat**. A tactic is a move (quiet, check or capture)
> that, against every reply, mates or wins material (at least a pawn), the captures and checks that
> follow included, and whose gain survives the defender's quiet resources. A threat is a tactic the
> opponent would have if the side to move passed: quiet threats (forks, double attacks, discovered
> attacks, mate threats) are included.

If the position is quiescent, the trace opens with the block below and continues as usual. If it is
not, the block says why and **the static analysis is not produced**, because it would describe a position
in flux; only the details of the algorithm follow. Search the position (`go`) instead.

```
================================================================
>>> QUIESCENCE: NOT QUIESCENT <<<
  - Black threatens, if it were its move: d4c2 e1d1 c2a1, winning 500 cp of material.
STATIC ANALYSIS HAS NO MEANING HERE, so it is not produced: the evaluation, the
Master's Verdict, the school's view and the technical modules would describe a
position in flux. Search the position (go), or evaluate the quiet position that
follows the forced play.
================================================================
```

The algorithm (the side to move is "us"; every step is printed in `=== QUIESCENCE ANALYSIS ===`):

| Step | What it does |
|------|--------------|
| 0. Terminal | No legal move: checkmate or stalemate (status **TERMINAL**). |
| 1. Check | Us in check: the reply is forced, not quiescent. |
| 2. Tactics of us | Tactical search: every legal move of ours, every legal reply, then a quiescence search for us (captures with SEE >= 0 and promotions, and at its first ply the quiet checks, so that mates in two and forks with check are seen; all evasions in check; no legal move in check is mate). Alpha-beta on the material only (P 100, N 300, B 300, R 500, Q 900): the positional terms would make any move look like a gain. A material gain of at least a pawn is then **verified** by a null-window search of five full plies, which gives the defender its quiet resources (in the Ruy Lopez, 4.Bxc6 dxc6 5.Nxe5 seems to win a pawn and is refuted by 5...Qd4); a gain that does not survive it is reported as refuted. |
| 3. Threats of them | The same search for the opponent after a null move. |
| 4. Tension | The even exchanges available to us (SEE = 0): reported, they do not change the material. |
| 5. Verdict | **QUIESCENT** only if steps 0-3 find nothing, otherwise **NOT QUIESCENT** with the reasons. |

The horizon is two full plies plus the captures and checks that follow (five plies for the
verification): combinations that need two quiet moves of the attacker are not "static" any more and are
left to the search. The cost is small (a few thousand nodes of a material-only search, a fraction of a
second).

## The Master's Verdict

It opens with `>>> COMPLETE HUMAN EVALUATION (The Master's Verdict) <<<` and
`Seen from <side>'s side: <side> is to move.`, then:

| Section | What it says | How to use it |
|---------|--------------|---------------|
| **OVERALL EVALUATION** | Evaluation (White's point of view) and expected score; material; quiet or sharp position; what counts most, term by term (king safety, threats, mobility, pawn structure, passed pawns, space), then the dynamic terms (mobility, king safety, threats) and the structural ones in cp; game phase, from the material on the board (material phase, and the stage by the move number, which can differ); most likely result; Shashin's advice and zone. | Choose the character of your play: maneuvering, concrete calculation, defence. |
| **EVALUATION FACTORS** | The terms in favour of each side (cp), the terms of the pieces said with their owner ("the poor placement of Black's bishop" when only Black has one), and the prospects in the middlegame against the endgame. | Keep the pieces or simplify. |
| **URGENT MATTERS** | Check, the opponent's threat (what he would do if you passed), an immediate tactic; otherwise "Nothing urgent". | Deal with it before anything else. |
| **PIECE EVALUATION** | The first task, improving your least effective piece, then your most effective one (their value against the equivalent enemy pieces: a piece without counterpart is chosen only when no other is left), the opponent's problem piece and best unit; bad bishops, knights on outposts, rooks on open files or on the seventh rank, the bishop pair. | Makogonov's principle: improve your worst piece. |
| **TRADES AND SIMPLIFICATION** | One advice: the rule of the material (ahead: trade pieces; behind: avoid trades), the trades against it said as exceptions; an exchange named only when it is worth at least 30 cp (50 against the rule) and between pieces in contact or out of their starting squares; the queens kept on when the enemy king is exposed; no trade named in check or under a threat. Then every value in numbers, as the static evaluation gives it (best and worst exchange, queen trade, all the rooks), which the advice weighs with the material and the kings. | Choose your trades. |
| **GEOMETRY AND STRUCTURE** | Pawns (weaknesses, passed pawns and the ones protected by a pawn, tension, breaks), space and files, key squares (the outposts, said as such when the side has no knight; the square where a piece would stand best). | Targets, outposts, the files for the rooks. |
| **KING SAFETY** | Your king and the enemy king (shield, attacks around them). | Attack or defend first. |
| **THE PLAN** | The move to play, with the evaluation after it and why; the alternatives; the next steps; prophylaxis (the opponent's most useful idea). | The concrete plan of the next moves. |
| **IN A NUTSHELL** | A few short lines: who is better and with what material; the elements that decide (the kings, the passed pawns that decide, the weak pawns); the move to play and the piece to improve; the trades in one line. | The summary to remember. |

With a forced mate (for or against the side to move) the verdict is short: the evaluation, the plan
and the summary. With no legal move (checkmate, stalemate) there is no verdict: the quiescence block
says TERMINAL.

### The school's view

With a *Chess School* other than `base`, the verdict is followed by a section that opens with a line of
64 `=` and `>>> THE SCHOOL'S VIEW: <school> <<<`, and ends with a line of 64 `=`:

| Section | What it says |
|---------|--------------|
| **EMPHASIS** | The concepts the school weights differently from the base (percent, middlegame/endgame). |
| **HOW THE SCHOOL READS THE POSITION** | The concepts of the evaluation that matter here, in the words of the school, by importance. |
| **PRINCIPLES OF THE SCHOOL THAT APPLY** | Every principle that applies, for each side: value (cp), its sentence with the squares it is about, and its source (game, book). |
| **EXCEPTIONS, PRIORITIES AND REQUIREMENTS** | The principles that are relevant but do not apply, and why: their exception holds, a stronger principle prevails, or a concept or principle they require is missing. |
| **CONNECTIONS BETWEEN THE CONCEPTS** | The relations of the ontology that are visible in the position (a concept that favours, opposes or still lacks another). |
| **IN THE SCHOOL'S WORDS** | Which side the principles of the school favour, and by how much. |

With `base` this section is not printed and the output is the same as before.

## Technical parameters and details

| Block | Content |
|-------|---------|
| **GENERAL INFORMATION** | As before: final evaluation (cp and win probability), Shashin zone, game phase. |
| **ADVANCED GENERAL MODULES** | *New*: side to move and its win probability, strategic outlook of the zone, phase advantage (sum of all the terms, middlegame against endgame). |
| **QUIESCENCE ANALYSIS** | *New*: the steps of the quiescence algorithm (see [Quiescence](#quiescence)): terminal position, check, the tactics of the side to move and the threats of the opponent (line, material won or mate, refuted gains, nodes), the tension, the verdict. It follows the evaluation matrix. |
| **DETAILED EVALUATION MATRIX (cp)** | *New*: every term for White, for Black and the net advantage, MG and EG, and the raw total. |
| **Element rows and SUBELEMENTS** | As before (see the [Metrics Table](#metrics-table)): Material, Imbalances, Pawns, Passed, Knights, Bishops, Rooks, Queens, King safety, Threats, Mobility, Space, Winnable. |
| **ADVANCED ... MODULES** | *New*, after each element: its score per colour (cp), the diagnostics of the element (outposts, open files, blockades, color complexes...), what changes in simplified scenarios (for example after a queen trade) and an **OTB STRATEGIC SYNTHESIS** (Theory / Action). |
| **KING SAFETY & THREATS SUBELEMENTS** | *New*: king safety (pawn shelter, attackers) and tactical threats (hanging pieces, forks, pins) per colour, their audit and the effect of a queen trade. |
| **CHESS SCHOOL** | *New*: the active school and the files it is made of, the number of principles and of constants changed, and the concepts realised by each side, and the table of the relevant principles (concept, side, outcome: applied, exception, overridden or blocked, by what, MG, EG, total, scale, squares). With `base` one line says that the original evaluation is in use. The **School** row of the evaluation matrix is the sum of the principles. |
| **FINAL SUMMARY**, **ADVANCED MAKOGONOV MODULES** | Makogonov ranking, as before; *new*: the direction in which to reroute the worst piece (in the endgame the king too) and the most valuable piece. |
| **Legal moves sorted by static activity**, **Best move** | As before, but every move is now evaluated with the quiet evaluation (captures resolved): a capture no longer looks winning when the recapture is on the board. |
| **COUNTERFACTUAL ANALYSIS: PLANS** | *New*: 1. piece values by ablation (what each piece is worth here) and their efficiency; 2. trade advisor; 3. threats (what the opponent would do if the side to move passed); 4. candidate plans (quiet value, gain against passing, why); 4b. two-ply check (after the opponent's best reply); 5. pawn breaks and tension; 6. maneuvers (Makogonov); 7. the opponent's ideas (prophylaxis). |

Also corrected in Alexander 9: the trace never takes the lazy exits of the evaluation (before, in
unbalanced positions, mobility, king safety, threats and space could be left at zero in the trace).

The formal syntax (EBNF) and the semantics of the classical modules are in
[doc/AlexanderTraceSpecification.docx](doc/AlexanderTraceSpecification.docx).

## Metrics Table

The classical modules of the technical part, and what each level of player can take from them:

| Section | Element / Sub-Element | Utility for Beginner (The "What") | Utility for Intermediate (The "Why") | Utility for Advanced (The "How") | Utility for Expert (The "How and Beyond") |
|---------|----------------------|-----------------------------------|--------------------------------------|----------------------------------|------------------------------------------|
| **1. General Information** | | | | | |
| | Final evaluation | Look at the score: + is advantage for White, - for Black. The percentage tells you who is more likely to win. | Understand the magnitude of the advantage. A score of +1.00 is like having an extra pawn. Use the percentage to understand how difficult it is to convert the advantage. | Analyze the stability of the evaluation. If it changes a lot, the position is tactical and uncertain. If stable, the advantage is strategic and solid. | Relate the evaluation to the engine's WDL (Win-Draw-Loss) model to understand conversion probabilities with perfect play. |
| | Shashin Zone | Tells you what "type" of position it is: Tal (attack), Petrosian (defense), Capablanca (strategy/endgame). | Use the classification to orient your general plan. If it's "Tal", look for tactical opportunities. If "Petrosian", improve safety. | Adapt move choices to the style required by the zone. In a "Capablanca" position, prioritize long-term plans and structures. | Integrate Shashin classification with other metrics (e.g., Density, Center) for holistic understanding and to anticipate phase transitions. |
| | Game Phase | Indicates if you're in Opening, Middlegame, or Endgame. | Understand how piece values and plans change. King safety is vital in middlegame, king activity is crucial in endgame. | Use game phase to interpret the terms table scores (MG vs EG) and understand which advantages are long-term. | Analyze the numerical phase value to predict the exact transition point and prepare the position for the next phase. |
| **2. Summary Table** | | | | | |
| | Terms Table (MG/EG/Total) | Look at the "Total" column to see who has advantage and in which category (e.g., "White wins due to Mobility"). | Compare MG (middlegame) and EG (endgame) values. A "Pawns" advantage might be more important in EG, while "Threats" is crucial in MG. | Analyze individual values to identify the precise source of advantage/disadvantage and build a plan to accentuate or neutralize it. | Look for significant discrepancies between terms. High "Mobility" but low "King Safety" indicates dynamic but risky advantage. |
| **3. Material Analysis** | | | | | |
| | Bishop Pair | Tells you if you have the "bishop pair", which is usually an advantage. | Understand that the bishop pair is strong in open positions. Try to open the game if you have it, or keep it closed if your opponent has it. | Quantify the bishop pair advantage from the summary table and plan how to use it to control key diagonals. | Evaluate the strength of the pair relative to pawn structure. If pawns are blocked on the wrong color, the advantage may be null or negative. |
| | Material Imbalances | Shows non-standard exchanges (e.g., Rook vs. Bishop+Knight) and tells you who benefits. | Learn the characteristics of common imbalances. A Queen is often stronger than two Rooks in complex positions, but weaker in simple endgames. | Base your strategy on the imbalance. If you have minor pieces against a Rook, try to create outposts and exploit their flexibility. | Analyze the imbalance based on piece coordination. The numerical value is only a guide; the pieces' ability to work together is decisive. |
| **4. Pawn Structure** | | | | | |
| | Islands, doubled, isolated, etc. | Identify weaknesses in your pawns and your opponent's. Fewer weaknesses are better. | Understand that every weakness is a potential target. An isolated pawn can be attacked, a backward pawn can be blocked. | Formulate a long-term plan based on weaknesses. If opponent has an isolated pawn, concentrate your pieces to attack it. | Evaluate weaknesses dynamically. A doubled pawn can be a weakness, but can also control important squares or open a file. |
| | Weak squares | Indicates squares in your position not defended by pawns that the opponent could use. | Understand that a weak square is a "hole" in your position, an invitation for enemy pieces to settle there (outpost). | Develop a plan to control opponent's weak squares with your pieces, or to cover yours with defensive maneuvers. | Use the concept of "weak square complex" (e.g., all light squares) to strategically dominate the opponent. |
| **5. Passed Pawns** | | | | | |
| | Position and classification | Tells you if you have a "passed pawn", a pawn that cannot be stopped by opponent's pawns. It's a very strong threat. | Distinguish between a strong passed pawn (supported) and a weak one (blocked, easy to attack). Understand the importance of the promotion "race". | Evaluate the real threat of the pawn based on its distance from promotion and opponent king's control of the promotion square. | Use the passed pawn not only as a promotion threat, but also to divert opponent's pieces and create weaknesses elsewhere on the board. |
| **6. Line Control** | | | | | |
| | Open files and diagonals | Suggests where to place your heavy pieces (Rooks, Queen) and Bishops to be more effective. | Apply the principle: occupy open files with Rooks to penetrate enemy territory. Use open diagonals for Bishops. | Coordinate your pieces to simultaneously control multiple lines, creating unsustainable pressure and multiple threats. | Evaluate line control relative to entry points. An open file is useless if all entry squares are controlled by the opponent. |
| **7. Dvoretsky's Rule** | | | | | |
| | Opposite-colored bishop endgames | Warns you that you're in an opposite-colored bishop endgame, which often ends in a draw even with an extra pawn. | Understand the drawing tendencies, but also attacking possibilities if other pieces remain. The side with initiative can create threats the other bishop cannot parry. | Apply Dvoretsky's rules: if you're winning, create a passed pawn; if you're losing, build a fortress and block opponent's pawns. | Analyze pawn positions relative to bishop colors. Pawns blocked on the same color as your bishop are weak and limit the piece. |
| **8. Packing Density** | | | | | |
| | Density calculation and Shashin analysis | Indicates if the position is "dense" (crowded) or "sparse" (open). | In dense positions, Knights are often superior to Bishops. In sparse positions, Bishops and Rooks dominate. | Use density to decide which pieces to exchange. In a dense position, try to trade your opponent's "bad" bishop. | Link density to Shashin Zone. A "dense" and "Tal" position suggests an attack with sacrifices to open lines. |
| **9. Center Analysis** | | | | | |
| | Center type | Tells you if the center is Open, Closed, Static, mobile or Dynamic. This determines the general plan. | Learn typical plans: in closed centers, attack on the wings. In open centers, piece play and king safety are fundamental. | Choose moves that fit the center type. In a dynamic center, priority is initiative and precise calculation of variations. | Plan center transformation. Try to open a closed center to your advantage or block a dynamic center if under pressure. |
| **10. Makogonov Ranking** | | | | | |
| | Unit ranking and Piece to improve | Shows your "worst" or least active piece. Try to find it a better square. | Apply the principle of "improving the worst-placed piece". Often, activating a passive piece improves the entire position. | Use this ranking as a concrete guide for your next 2-3 moves, focusing on activating the identified piece. | Consider the ranking prophylactically: identify opponent's worst piece and plan how to prevent its improvement. |
| **11. Mobility by Areas** | | | | | |
| | Distribution and Kasparov's Principle | Shows which part of the board your pieces have more freedom of movement (queenside, center, kingside). | Apply Kasparov's principle: attack where you have more mobility. If your pieces are more active on the kingside, that's where you should create threats. | Use mobility analysis to decide where to make pawn breaks, opening lines for your most active pieces. | Analyze the "delta" of mobility. A slight advantage is not enough; look for areas with strong mobility imbalance to launch a decisive attack. |
| **12. Space Analysis** | | | | | |
| | Space per area and Area control | Tells you if you have more "space" than your opponent. Having more space is an advantage because your pieces move more easily. | Understand that a space advantage limits opponent's options. Try to "suffocate" their pieces and prevent coordination. | Transform space advantage into an attack. Use extra space to reorganize your pieces and create pressure points on the enemy's weak side. | Manage the risk of overextension. A large space advantage can also create weaknesses that an experienced opponent can exploit with counterplay. |
| **13. Expansion Factor** | | | | | |
| | Center of gravity and Expansion delta | Measures how far your pieces have advanced into enemy territory. The more advanced, the more aggressive you are. | Link expansion to initiative. Whoever has the more advanced "center of gravity" usually dictates the game's pace. | Use this metric in "Capablanca" (strategic) positions to evaluate who is making territorial progress. If behind, consolidate; if ahead, keep pushing. | Evaluate the stability of your center of gravity. Overly advanced pieces without adequate support can become targets and turn into weaknesses. |
| **14. Ordered Legal Moves** | | | | | |
| | Complete list and Activity score | The first move in the list is the best one for the static evaluation (no search: tactics beyond the captures are not seen). | Look at the first 2-3 moves. If their scores are very similar, you have more than one good option. If one move is clearly superior, it's almost certainly best. | Examine the entire list to find interesting "candidate" moves the engine doesn't rank first but might better fit your style or a long-term plan. | Analyze move ordering to understand engine heuristics. A tactical move (capture, check) will always be on top, but a quiet move with a good score is strategically very significant. |

## Reading the output of eval from a program

- Read the output up to the `readyok` that answers an `isready` sent right after `eval`: the last
  line depends on the version (from Alexander 9 the counterfactual analysis follows `Best move:`).
- The output opens with a block between two lines of 64 `=` that starts with
  `>>> QUIESCENCE: <status> <<<`, where the status is `QUIESCENT`, `NOT QUIESCENT` or `TERMINAL`. Only
  with `QUIESCENT` does the static analysis follow; otherwise only `=== QUIESCENCE ANALYSIS ===` follows.
- The verdict is everything before the `TECHNICAL PARAMETERS AND DETAILS` separator: it starts after
  `>>> COMPLETE HUMAN EVALUATION (The Master's Verdict) <<<` and ends with a line of 64 `=`.
  With a chess school, the line of 64 `=` and `>>> THE SCHOOL'S VIEW: ... <<<` that may follow open the
  school's view, which also ends with a line of 64 `=`.
- The lines of the older trace are printed unchanged. Every block added by Alexander 9 starts with a
  line of 64 `=` followed by a title `=== ... ===`, and runs up to the next element row
  (`Name | mg eg total |`), `FINAL SUMMARY` or `Legal moves sorted by static activity`; the
  counterfactual analysis runs to the end. Besides these, `=== ADVANCED GENERAL MODULES ===` and the
  evaluation matrix come between `=== GENERAL INFORMATION ===` and the `ELEMENT | MG EG Total` header.
  A parser written for the older trace can skip all of them.
- In check, and in any position that is not quiescent, there is no static analysis: see the first item.

## What to expect from Syzygybases?

If the engine is searching a position that is not in the tablebases (e.g.
a position with 8 pieces), it will access the tablebases during the search.
If the engine reports a very large score (typically 153.xx), this means
that it has found a winning line into a tablebase position.

If the engine is given a position to search that is in the tablebases, it
will use the tablebases at the beginning of the search to preselect all
good moves, i.e. all moves that preserve the win or preserve the draw while
taking into account the 50-move rule.
It will then perform a search only on those moves. **The engine will not move
immediately**, unless there is only a single good move. **The engine likely
will not report a mate score even if the position is known to be won.**

It is therefore clear that this behaviour is not identical to what one might
be used to with Nalimov tablebases. There are technical reasons for this
difference, the main technical reason being that Nalimov tablebases use the
DTM metric (distance-to-mate), while Syzygybases use a variation of the
DTZ metric (distance-to-zero, zero meaning any move that resets the 50-move
counter). This special metric is one of the reasons that Syzygybases are
more compact than Nalimov tablebases, while still storing all information
needed for optimal play and in addition being able to take into account
the 50-move rule.

## Large Pages

Stockfish supports large pages on Linux and Windows. Large pages make
the hash access more efficient, improving the engine speed, especially
on large hash sizes. Typical increases are 5..10% in terms of nodes per
second, but speed increases up to 30% have been measured. The support is
automatic. Stockfish attempts to use large pages when available and
will fall back to regular memory allocation when this is not the case.

### Support on Linux

Large page support on Linux is obtained by the Linux kernel
transparent huge pages functionality. Typically, transparent huge pages
are already enabled and no configuration is needed.

### Support on Windows

The use of large pages requires "Lock Pages in Memory" privilege. See
[Enable the Lock Pages in Memory Option (Windows)](https://docs.microsoft.com/en-us/sql/database-engine/configure-windows/enable-the-lock-pages-in-memory-option-windows)
on how to enable this privilege, then run [RAMMap](https://docs.microsoft.com/en-us/sysinternals/downloads/rammap)
to double-check that large pages are used. We suggest that you reboot
your computer after you have enabled large pages, because long Windows
sessions suffer from memory fragmentation which may prevent Stockfish
from getting large pages: a fresh session is better in this regard.

## Compiling Stockfish yourself from the sources

Stockfish has support for 32 or 64-bit CPUs, certain hardware
instructions, big-endian machines such as Power PC, and other platforms.

On Unix-like systems, it should be easy to compile Stockfish
directly from the source code with the included Makefile in the folder
`src`. In general it is recommended to run `make help` to see a list of make
targets with corresponding descriptions.

```
    cd src
    make help
    make build ARCH=x86-64-modern
```

When not using the Makefile to compile (for instance with Microsoft MSVC) you
need to manually set/unset some switches in the compiler command line; see
file *types.h* for a quick reference.

When reporting an issue or a bug, please tell us which version and
compiler you used to create your executable. These informations can
be found by typing the following commands in a console:

```
    ./stockfish compiler
```

## Understanding the code base and participating in the project

Stockfish's improvement over the last couple of years has been a great
community effort. There are a few ways to help contribute to its growth.

### Donating hardware

Improving Stockfish requires a massive amount of testing. You can donate
your hardware resources by installing the [Fishtest Worker](https://github.com/glinscott/fishtest/wiki/Running-the-worker:-overview)
and view the current tests on [Fishtest](https://tests.stockfishchess.org/tests).

### Improving the code

If you want to help improve the code, there are several valuable resources:

* [In this wiki,](https://www.chessprogramming.org) many techniques used in
Stockfish are explained with a lot of background information.

* [The section on Stockfish](https://www.chessprogramming.org/Stockfish)
describes many features and techniques used by Stockfish. However, it is
generic rather than being focused on Stockfish's precise implementation.
Nevertheless, a helpful resource.

* The latest source can always be found on [GitHub](https://github.com/official-stockfish/Stockfish).
Discussions about Stockfish take place in the [FishCooking](https://groups.google.com/forum/#!forum/fishcooking)
group and engine testing is done on [Fishtest](https://tests.stockfishchess.org/tests).
If you want to help improve Stockfish, please read this [guideline](https://github.com/glinscott/fishtest/wiki/Creating-my-first-test)
first, where the basics of Stockfish development are explained.


## Terms of use

Alexander is free and distributed under the
[**GNU General Public License version 3**][license-link] (GPL v3). Essentially,
this means you are free to do almost exactly what you want with the program,
including distributing it among your friends, making it available for download
from your website, selling it (either by itself or as part of some bigger
software package), or using it as the starting point for a software project of
your own.

The only real limitation is that whenever you distribute Brainlearn in some way,
you MUST always include the license and the full source code (or a pointer to
where the source code can be found) to generate the exact binary you are
distributing. If you make any changes to the source code, these changes must
also be made available under GPL v3.

## Acknowledgements

Stockfish uses neural networks trained on [data provided by the Leela Chess Zero
project][lc0-data-link], which is made available under the [Open Database License][odbl-link] (ODbL).


[authors-link]:       https://github.com/official-stockfish/Stockfish/blob/master/AUTHORS
[build-link]:         https://github.com/official-stockfish/Stockfish/actions/workflows/stockfish.yml
[commits-link]:       https://github.com/official-stockfish/Stockfish/commits/master
[discord-link]:       https://discord.gg/GWDRS3kU6R
[issue-link]:         https://github.com/official-stockfish/Stockfish/issues/new?assignees=&labels=&template=BUG-REPORT.yml
[discussions-link]:   https://github.com/official-stockfish/Stockfish/discussions/new
[fishtest-link]:      https://tests.stockfishchess.org/tests
[guideline-link]:     https://github.com/official-stockfish/fishtest/wiki/Creating-my-first-test
[license-link]:       https://github.com/official-stockfish/Stockfish/blob/master/Copying.txt
[programming-link]:   https://www.chessprogramming.org/Main_Page
[programmingsf-link]: https://www.chessprogramming.org/Stockfish
[readme-link]:        https://github.com/official-stockfish/Stockfish/blob/master/README.md
[release-link]:       https://github.com/official-stockfish/Stockfish/releases/latest
[src-link]:           https://github.com/official-stockfish/Stockfish/tree/master/src
[stockfish128-logo]:  https://stockfishchess.org/images/logo/icon_128x128.png
[uci-link]:           https://backscattering.de/chess/uci/
[website-link]:       https://stockfishchess.org
[website-blog-link]:  https://stockfishchess.org/blog/
[wiki-link]:          https://github.com/official-stockfish/Stockfish/wiki
[wiki-compile-link]:  https://github.com/official-stockfish/Stockfish/wiki/Compiling-from-source
[wiki-uci-link]:      https://github.com/official-stockfish/Stockfish/wiki/UCI-&-Commands
[wiki-usage-link]:    https://github.com/official-stockfish/Stockfish/wiki/Download-and-usage
[worker-link]:        https://github.com/official-stockfish/fishtest/wiki/Running-the-worker
[lc0-data-link]:      https://storage.lczero.org/files/training_data
[odbl-link]:          https://opendatacommons.org/licenses/odbl/odbl-10.txt

[build-badge]:        https://img.shields.io/github/actions/workflow/status/official-stockfish/Stockfish/stockfish.yml?branch=master&style=for-the-badge&label=stockfish&logo=github
[commits-badge]:      https://img.shields.io/github/commits-since/official-stockfish/Stockfish/latest?style=for-the-badge
[discord-badge]:      https://img.shields.io/discord/435943710472011776?style=for-the-badge&label=discord&logo=Discord
[fishtest-badge]:     https://img.shields.io/website?style=for-the-badge&down_color=red&down_message=Offline&label=Fishtest&up_color=success&up_message=Online&url=https%3A%2F%2Ftests.stockfishchess.org%2Ftests%2Ffinished
[license-badge]:      https://img.shields.io/github/license/official-stockfish/Stockfish?style=for-the-badge&label=license&color=success
[release-badge]:      https://img.shields.io/github/v/release/official-stockfish/Stockfish?style=for-the-badge&label=official%20release
[website-badge]:      https://img.shields.io/website?style=for-the-badge&down_color=red&down_message=Offline&label=website&up_color=success&up_message=Online&url=https%3A%2F%2Fstockfishchess.org
