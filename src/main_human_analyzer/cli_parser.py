# src/main_human_analyzer/cli_parser.py
import argparse

def create_arg_parser():
    """
    Creates and returns the command line argument parser.
    """
    parser = argparse.ArgumentParser(
        description="'Alexander Avatar' Chess Analysis System.",
        epilog="""Example: 
  python main.py mygames.pgn --mode analyze --concurrency 4 
  --player-elo 1600 --player-name "Di Benedetto, Edoardo"
  --threads 2 --hash 256 --syzygy-path "C:/syzygy" 
  --time-per-move 2000 --max-examples 5

  For Flow E (DB Improver: whose Elo follows the adjudicated results):
  python main.py analysis_data/all.pgn --flusso-e-batch
  --engine-path "chess_engines/alexander.exe"
  --output-pgn "output/improved_database.pgn"
  --player-name "Di Benedetto, Edoardo"   (his Elo only)
  --player-name both                      (both players of every game)

  For Flow F (Experience Improver from PGN & Traits):
  python main.py mygames.pgn --flusso-f-batch
  --input-exp "analysis_data/experience.exp"
  --hashkey-generator "chess_engines/hashkeygenerator.exe"
  --traits-ptr "analysis_data/traits.ptr"
  --output-exp "output/improved_experience.exp"

  For Flow H (Repertoire Advisor: differences between two Polyglot books):
  python main.py --flusso-h-advisor
  --book-orig "analysis_data/bookOrig.bin"
  --book-new "analysis_data/bookTotalRL.bin"
  --player-name "Di Benedetto, Edoardo"

  For Flow J (Repertoire Builder: the player's Polyglot repertoire from his games):
  python main.py --flusso-j-builder
  --player-name "Di Benedetto, Edoardo"
  --games-db "analysis_data/Edoardo-Di-Benedetto.pgn"
  --output-bin "output/Repertoire_Di_Benedetto__Edoardo.bin"

  For Flow J (Book of all the players: every game of one or more databases, merged):
  python main.py --flusso-j-builder --all-players
  --games-db "analysis_data/all.pgn;analysis_data/twic_2025.pgn"
  --book-min-games 2 --output-bin "output/Book_All_Players.bin"

  For Flow I (Good Games Collector: the player's good games, ready for Flow A):
  python main.py --flusso-i-collector
  --player-name "Di Benedetto, Edoardo" --player-elo 2450
  --games-db "analysis_data/Edoardo-Di-Benedetto.pgn"

  For Flow I, downloading the games from Lichess and from the player's Chess.com account:
  python main.py --flusso-i-collector
  --player-name "Di Benedetto, Edoardo" --player-elo 2450
  --games-online --chesscom-user eragon02

  For Flow K (Quality Games Downloader: the most recent long games of an Elo band, from the web):
  python main.py --flusso-k-downloader --player-elo 2450 --games-count 500
  --output-quality-pgn "output/Quality_Games_Expert.pgn"

  For Flow B with the static analysis of both engines (Expert school) and the clock times
  recovered from the original games (PGN annotated by an older version):
  python main.py "output/games_annotated_Rossi__Mario.pgn" --mode generate
  --player-name "Rossi, Mario" --player-elo 2450
  --engine-path "chess_engines/alexander.exe" --shashchess-path "chess_engines/shashchess.exe"
  --clocks-from "analysis_data/games.pgn"
  (logo of the player in the card: --player-logo "output/Rossi.png", otherwise the one next to
  the avatar, otherwise his photo from Wikipedia or from his FIDE profile; --no-logo-download
  to stay offline)
        """
    )
    
    # Positional argument (optional for some flows like Flow G)
    parser.add_argument("pgn_file", nargs="?", default="", help="Path to the input PGN file.")

    # ===== FLOW F: EXPERIENCE IMPROVER (NEW) =====
    flow_f_group = parser.add_argument_group(
        'Experience Improver (Flow F)',
        'Improves an experience .exp file using positional traits and Zobrist hashes.'
    )
    flow_f_group.add_argument(
        "--flusso-f-batch",
        action="store_true",
        default=False,
        help="Activates Flow F (Experience Improver using PGN, Zobrist external generator, and traits.ptr)."
    )
    flow_f_group.add_argument(
        "--input-exp",
        type=str,
        default="experience.exp",
        help="Path to the input experience (.exp) file."
    )
    flow_f_group.add_argument(
        "--output-exp",
        type=str,
        default="output/improved_experience.exp",
        help="Path for saving the improved experience (.exp) file."
    )
    flow_f_group.add_argument(
        "--hashkey-generator",
        type=str,
        default="hashkeygenerator",
        help="Path to the external hashkeygenerator executable (no ext on Linux, .exe on Windows)."
    )
    flow_f_group.add_argument(
        "--source-filter",
        choices=['H', 'NN'],
        default="H",
        help="Traits database source filter ('H' for human traits, 'NN' for neural traits)."
    )

    # ===== FLOW G: AVATAR ENGINE GENERATOR =====
    flow_g_group = parser.add_argument_group(
        'Avatar Engine Generator (Flow G)',
        'Compila in batch l\'engine personalizzato imbeddando l\'avatar senza intaccare i sorgenti raw.'
    )
    flow_g_group.add_argument(
        "--flusso-g-generator",
        action="store_true",
        default=False,
        help="Attiva il Flusso G per la build del motore Avatar."
    )
    flow_g_group.add_argument(
        "--input-avt",
        type=str,
        help="Percorso verso il file .avt appena generato."
    )
    flow_g_group.add_argument(
        "--input-school",
        type=str,
        default=None,
        help="Flows G, 12 and 14: the chess school of the player (.ont, written by Flows A/B next to the avatar). "
             "Flow G embeds it in the engine (default of 'Chess School'); Flow 12 embeds it in the offline card; "
             "Flow 14 (N) writes its view before each move of the player. Default: the school named in the card "
             "(Flow 12), or school_<name>.ont next to the .avt; none: the base ontology."
    )
    flow_g_group.add_argument(
        "--alexander-repo",
        type=str,
        help="Percorso della directory del repository Alexander clonato."
    )

    # ===== FLOW H: REPERTOIRE ADVISOR =====
    flow_h_group = parser.add_argument_group(
        'Repertoire Advisor (Flow H)',
        'Compares two Polyglot (.bin) repertoires of the same player (original vs reinforced by the '
        'learning games of his avatar) and writes the differences as advice for the player: an HTML page '
        'for him, a text report and a PGN tree. The percentage the book gives to a move is read as the '
        'player\'s win probability with it: every move gets its Shashin zone, and every change of win '
        'probability is listed. Moves with weight 0 are the opponents\' moves. No engine, no hashkeygenerator. '
        '--player-name is needed; --opponent-name is optional.'
    )
    flow_h_group.add_argument(
        "--flusso-h-advisor",
        action="store_true",
        default=False,
        help="Activates Flow H (Repertoire Advisor)."
    )
    flow_h_group.add_argument(
        "--book-orig",
        type=str,
        help="Path to the original Polyglot book (.bin), built from the known games."
    )
    flow_h_group.add_argument(
        "--book-new",
        type=str,
        help="Path to the reinforced Polyglot book (.bin), built from the known games + the learning games."
    )
    flow_h_group.add_argument(
        "--opponent-name",
        type=str,
        help="Name of the opponent, when the repertoire is prepared against a specific opponent (optional)."
    )
    flow_h_group.add_argument(
        "--output-advice-html",
        type=str,
        default="output/repertoire_advice.html",
        help="Path for the page for the player (HTML, in English): boards, Shashin zones and win probability "
             "before and after the training games."
    )
    flow_h_group.add_argument(
        "--output-advice-txt",
        type=str,
        default="output/repertoire_advice.txt",
        help="Path for the advice report (plain text)."
    )
    flow_h_group.add_argument(
        "--output-advice-pgn",
        type=str,
        default="output/repertoire_advice.pgn",
        help="Path for the annotated tree of the differences (PGN)."
    )
    flow_h_group.add_argument(
        "--book-scope",
        choices=['opening', 'early-middlegame', 'middlegame', 'all'],
        default="early-middlegame",
        help="Game phases to compare, from the analyzer's game-phase formula: 'opening', "
             "'early-middlegame' (opening + transition to the middlegame, default), "
             "'middlegame' (up to the middlegame) or 'all' (the whole book)."
    )
    flow_h_group.add_argument(
        "--book-max-ply",
        type=int,
        default=0,
        help="Additional limit: compare only the first N plies (default: 0 = no limit). "
             "In Flow J: build the repertoire from the first N plies of each game only."
    )
    flow_h_group.add_argument(
        "--book-wp-scale",
        type=int,
        default=0,
        help="Book weight that means 100%% win probability (default: 0 = detected from the highest "
             "weight in the books: 100, 1000, 10000 or 65535)."
    )
    flow_h_group.add_argument(
        "--line-plies",
        type=int,
        default=8,
        help="Plies of the book line shown after a new move (default: 8)."
    )

    # ===== FLOW J: REPERTOIRE BUILDER =====
    flow_j_group = parser.add_argument_group(
        'Repertoire Builder (Flow J)',
        'Builds a Polyglot book (.bin) from a PGN database, with the algorithm of ShashGui: for every '
        'position, the moves played, weighted by frequency, wins, draws and Elo (the weights of a position '
        'add up to 100). Two modes: the repertoire of a player (--player-name: his moves only; database '
        'default: analysis_data/<Name>-<Surname>.pgn) or the book of all the players (--all-players, or '
        '--player-name all: every move of every game of one or more databases merged, weighted from the '
        'side of who played it; --games-db is needed). No engine is needed.'
    )
    flow_j_group.add_argument(
        "--flusso-j-builder",
        action="store_true",
        default=False,
        help="Activates Flow J (Repertoire Builder)."
    )
    flow_j_group.add_argument(
        "--all-players",
        action="store_true",
        default=False,
        help="Flow J: build the book of all the players instead of the repertoire of one player: every move "
             "of every game, weighted from the side of who played it (his Elo against the opponent's, his "
             "results). The games of the databases are merged; the same game found twice counts once, and "
             "Chess960 / variant games are left out. Same as --player-name all."
    )
    flow_j_group.add_argument(
        "--book-min-games",
        type=int,
        default=1,
        help="Flow J: keep only the moves played at least N times in their position (default: 1 = all of "
             "them, as ShashGui). With a large database, 2 or 3 drop the moves played once only."
    )
    flow_j_group.add_argument(
        "--output-bin",
        type=str,
        default="output/repertoire.bin",
        help="Path for the book (Polyglot .bin). Default: output/repertoire.bin, or "
             "output/Book_All_Players.bin with --all-players."
    )

    # ===== FLOW I: GOOD GAMES COLLECTOR =====
    flow_i_group = parser.add_argument_group(
        'Good Games Collector (Flow I)',
        'Takes the games of a player since he reached the nominal Elo of his band (Intermediate 2000, '
        'Advanced 2200, Expert 2400; Beginner: all the games) and keeps the good games only: long time '
        'control, real and not too short games, opponents worth the game. Needs --player-name and '
        '--player-elo. With fewer than 40 good games the data are not sufficient (exit code 3). '
        'No engine is needed.'
    )
    flow_i_group.add_argument(
        "--flusso-i-collector",
        action="store_true",
        default=False,
        help="Activates Flow I (Good Games Collector)."
    )
    flow_i_group.add_argument(
        "--games-db",
        type=str,
        help="PGN database with the player's games: a path, or a file name looked for in analysis_data. "
             "Default: analysis_data/<Name>-<Surname>.pgn if it exists, otherwise the games are downloaded "
             "online (see --games-sources) and saved with that name. Also the database of Flow J, "
             "which never downloads; there several databases can be given, separated by ';', and their "
             "games are merged (e.g. \"all.pgn;twic.pgn\")."
    )
    flow_i_group.add_argument(
        "--games-online",
        action="store_true",
        default=False,
        help="Download the games online even if analysis_data/<Name>-<Surname>.pgn exists "
             "(the existing file is kept as .bak)."
    )
    flow_i_group.add_argument(
        "--games-sources",
        type=str,
        default=None,
        help="Online sources, when the games are downloaded: lichess (tournaments broadcast on Lichess: quick, "
             "the last few years), twic (The Week in Chess: every weekly issue, kept in analysis_data/twic; "
             "the first time it downloads them all, one at a time) or lichess,twic. Flow I only: chesscom "
             "(the long games of the player's Chess.com accounts, see --chesscom-user), alone or in the list "
             "(e.g. lichess,twic,chesscom). Default: lichess in Flow I, lichess,twic (all the sources) in Flow K."
    )
    flow_i_group.add_argument(
        "--chesscom-user",
        type=str,
        help="Flow I: the player's account on Chess.com (several separated by commas; the address of the "
             "profile page also works). Adds chesscom to the sources: only the rated games of standard "
             "chess with a long time control are kept (bullet, blitz, rapid, daily and variants are left "
             "out; --min-game-minutes 10 keeps the rapid games too); their Elo is the rating of Chess.com, "
             "not the FIDE Elo."
    )
    flow_i_group.add_argument(
        "--twic-first-issue",
        type=int,
        default=210,
        help="Oldest issue of The Week in Chess to read (default: 210, November 1998; 920 is June 2012). "
             "Also in Flow K."
    )
    flow_i_group.add_argument(
        "--twic-dir",
        type=str,
        help="Folder with the issues of The Week in Chess, twic<number>g.zip (default: analysis_data/twic). "
             "Also in Flow K."
    )
    flow_i_group.add_argument(
        "--fide-id",
        type=int,
        default=0,
        help="FIDE id of the player, for the online download from Lichess and The Week in Chess "
             "(default: 0 = found from name and Elo)."
    )
    flow_i_group.add_argument(
        "--games-since",
        type=str,
        help="Take the games from this date (YYYY, YYYY.MM or YYYY.MM.DD) instead of looking for the day "
             "the player reached the nominal Elo of his band. Flow K: do not search older games."
    )
    flow_i_group.add_argument(
        "--min-good-games",
        type=int,
        default=40,
        help="Good games needed to say that the data are sufficient (default: 40)."
    )
    flow_i_group.add_argument(
        "--min-moves",
        type=int,
        default=20,
        help="Shortest decisive game kept, in moves (default: 20). Also in Flow K."
    )
    flow_i_group.add_argument(
        "--min-moves-draw",
        type=int,
        default=30,
        help="Shortest draw kept, in moves (default: 30). Also in Flow K."
    )
    flow_i_group.add_argument(
        "--min-game-minutes",
        type=int,
        default=60,
        help="Long time control: minutes for each player over 60 moves (default: 60, the FIDE "
             "threshold for standard play). Also in Flow K."
    )
    flow_i_group.add_argument(
        "--allow-unrated-opponents",
        action="store_true",
        default=False,
        help="Keep the games against opponents without Elo and without title (default: left out, "
             "except in the Beginner band)."
    )
    flow_i_group.add_argument(
        "--exclude-events",
        type=str,
        help="Events to leave out: words of their names, separated by commas (e.g. \"Leon,Mainz\"). "
             "Also in Flow K."
    )
    flow_i_group.add_argument(
        "--output-good-pgn",
        type=str,
        default="output/good_games.pgn",
        help="Path for the good games (PGN)."
    )
    flow_i_group.add_argument(
        "--output-good-report",
        type=str,
        default="output/good_games.txt",
        help="Path for the report (plain text)."
    )

    # ===== FLOW K: QUALITY GAMES DOWNLOADER =====
    flow_k_group = parser.add_argument_group(
        'Quality Games Downloader (Flow K)',
        'Downloads from the web the most recent quality games of the Elo band of --player-elo (Beginner '
        '0-1999, Intermediate 2000-2199, Advanced 2200-2399, Expert 2400-3189): both players with the Elo in '
        'the band, long time control, over-the-board, real and not too short games, no duplicates. Sources '
        '(--games-sources, default all): lichess (the Lichess broadcasts: the monthly broadcast database, '
        'kept in analysis_data/lichess_db, plus the Lichess API for the days it does not have yet) and twic '
        '(The Week in Chess, kept in analysis_data/twic). Needs --player-elo and --games-count. Also uses '
        '--games-since, --twic-dir, --twic-first-issue, --min-moves, --min-moves-draw, --min-game-minutes and '
        '--exclude-events. No engine is needed.'
    )
    flow_k_group.add_argument(
        "--flusso-k-downloader",
        action="store_true",
        default=False,
        help="Activates Flow K (Quality Games Downloader)."
    )
    flow_k_group.add_argument(
        "--games-count",
        type=int,
        help="Flow K: how many games to download: the most recent ones; if the sources hold fewer, all those "
             "found."
    )
    flow_k_group.add_argument(
        "--lichess-db-dir",
        type=str,
        help="Flow K: folder with the monthly files of the Lichess broadcast database, "
             "lichess_db_broadcast_<year>-<month>.pgn.zst (default: analysis_data/lichess_db). Reading them "
             "needs the zstandard package (pip install zstandard) or Python 3.14."
    )
    flow_k_group.add_argument(
        "--output-quality-pgn",
        type=str,
        help="Flow K: path for the games (PGN). Default: output/Quality_Games_<Band>.pgn."
    )
    flow_k_group.add_argument(
        "--output-quality-report",
        type=str,
        help="Flow K: path for the report (plain text). Default: the PGN path with .txt."
    )

    # ===== FLOW D: CORRECTIVE STRATEGIC COACH =====
    flow_d_group = parser.add_argument_group(
        'Corrective Strategic Coach (Flow D)',
        'Activates the Shashin/Makogonov corrective coach. Requires ShashChess engine.'
    )
    flow_d_group.add_argument(
        "--only-flow-d-strategy",
        action="store_true",
        default=False,
        help="Activates Flow D (Corrective Coach). Uses ShashChess, ChessDB and Via Negativa annotation."
    )
    
    # ===== FLOW C: DETAILED HUMAN ANALYSIS =====
    flow_c_group = parser.add_argument_group(
        'Detailed Human Analysis (Flow C)',
        'Activates human-oriented narrative analysis. Disables Avatar/HTML generation.'
    )
    flow_c_group.add_argument(
        "--only_detailed_human_analysis",
        action="store_true",
        default=False,
        help="Activates Detailed Human Analysis (Flow C). Mutually exclusive with Avatar/Report generation."
    )
    flow_c_group.add_argument(
        "--output-detailed-pgn",
        type=str,
        help="Path for the annotated PGN output (used for Flow C and Flow D). Default: <input>_analysis.pgn"
    )
    flow_c_group.add_argument(
        "--redundancy-threshold",
        type=int,
        default=15,
        help="Centipawn threshold for redundancy filtering (default: 15). Lower = more annotations."
    )
    flow_c_group.add_argument(
        "--include-lichess",
        action="store_true",
        default=False,
        help="Include Lichess master database suggestions (pass flag to enable)."
    )
    flow_c_group.add_argument(
        "--enable-time-analysis",
        action="store_true",
        default=False,
        help="Enable psychological time analysis (Zeitnot detection) (pass flag to enable)."
    )
    
    # ===== FLOW M / 13: PLAYER DATABASE (CUMULATIVE ANNOTATED GAMES, CARD AND AVATAR BY VERSION) =====
    flow_m_group = parser.add_argument_group(
        'Flow M / 13: player database update',
        "Keeps the annotated games of a player, from which card and avatar are made, and updates them every "
        "block of new games (40 by default): duplicates out, only the new games annotated with Flow A (same engine "
        "and settings as the database), appended, card and avatar made again with Flow B on the whole database, "
        "snapshot, delta report with the KPIs of the new block against the previous ones, avatar as a candidate "
        "promoted only when it does not imitate the player worse than the previous version."
    )
    flow_m_group.add_argument("--flusso-m-update", action="store_true",
                              help="Run Flow M: add a block of new games to the database of the player.")
    flow_m_group.add_argument("--player-db", type=str, default=None, metavar="DIR",
                              help="Folder of the database of the player (default: analysis_data/players/<name>).")
    flow_m_group.add_argument("--new-games", type=str, default=None, metavar="PGN",
                              help="PGN with the new games (for instance the good games of Flow I); the positional "
                                   "PGN argument is accepted too.")
    flow_m_group.add_argument("--min-new-games", type=int, default=40,
                              help="New games needed for a block (default: 40, the minimum to find a gap).")
    flow_m_group.add_argument("--force-block", action="store_true",
                              help="Accept a block with fewer new games than --min-new-games (the KPIs of the block "
                                   "will mostly say 'not enough data').")
    flow_m_group.add_argument("--promote", choices=["auto", "never"], default="auto",
                              help="Avatar promotion: 'auto' (default) compares the candidate with the promoted avatar "
                                   "on the moves of the new block; 'never' leaves the decision to --promote-avatar.")
    flow_m_group.add_argument("--promote-avatar", type=str, default=None, metavar="VERSION",
                              help="Make an avatar version (for instance v3) the promoted one and stop.")
    flow_m_group.add_argument("--rollback-avatar", action="store_true",
                              help="Go back to the avatar promoted before the current one and stop.")
    flow_m_group.add_argument("--db-status", action="store_true",
                              help="Print the content of the player database (blocks, snapshots, avatars) and stop.")
    flow_m_group.add_argument("--fidelity-max-positions", type=int, default=600,
                              help="Positions of the new block used to compare the avatars (default: 600; 0 = all).")
    flow_m_group.add_argument("--strength-games", type=int, default=0,
                              help="Games of the strength test of the candidate avatar against the reference "
                                   "configurations (default: 0 = no test; 40 or more for a release).")

    # ===== TECHNICAL CARD (FLOWS A AND B): ENGINE TRACES AND TIME MANAGEMENT =====
    card_group = parser.add_argument_group(
        'Technical card (Flows A and B)',
        "Static analysis of the positions to study (UCI command 'eval', depth 0, no search: the card shows the "
        "Master's Verdict of Alexander for every player, of ShashChess too for the Expert school, 2400 Elo and "
        "above), the logo of the player, the Competitive Profile tab (written by the analyzer from the evidence "
        "package) and the Time Management tab (clock times [%clk] / [%emt] of the PGN, kept by Flow A in the "
        "annotated PGN)."
    )
    card_group.add_argument(
        "--shashchess-path",
        type=str,
        default=None,
        help="ShashChess executable for the second static-analysis button of the positions to study (Expert "
             "school only, 2400 Elo and above, the level of an International Master; ignored below). Without it "
             "the positions have only Alexander's analysis."
    )
    card_group.add_argument(
        "--no-traces",
        action="store_true",
        default=False,
        help="No static analysis of the engines in the card (no engine buttons): the card is generated without "
             "starting the engines."
    )
    card_group.add_argument(
        "--player-logo",
        type=str,
        default=None,
        metavar="IMAGE",
        help="Image of the player for the header of the card (PNG, JPG, GIF, WEBP, SVG or BMP), embedded in the "
             "card. Default: the logo next to the avatar (<avatar>_logo.* or <avatar>.*, such as the .bmp written "
             "by Flow G), otherwise his photo from the web: the one of his Wikipedia page, when a page of a chess "
             "player with his name exists, otherwise the one of his FIDE profile (found by name and Elo, or by "
             "--fide-id). It is saved as <avatar>_logo.* for the next runs. No logo found: the card has none."
    )
    card_group.add_argument(
        "--no-logo-download",
        action="store_true",
        default=False,
        help="Do not look for the logo of the player on the web (Wikipedia, FIDE): only --player-logo or a logo "
             "next to the avatar."
    )
    card_group.add_argument(
        "--trace-max-positions",
        type=int,
        default=5000,
        help="Maximum number of positions to study with the static analysis of the engines, most serious errors "
             "first (default: 5000; 0 = all). Each analysis is one 'eval', no search."
    )
    card_group.add_argument(
        "--no-card-games",
        action="store_true",
        default=False,
        help="Do not embed the games in the card (block card-games: headers, moves and clocks of every game). "
             "Without them the offline card (Flow 12) has no game search and no game viewer. The references to "
             "the games under the positions stay."
    )
    card_group.add_argument(
        "--anonymize-opponents",
        action="store_true",
        default=False,
        help="Public demos: the names of the opponents become 'Opponent 1', 'Opponent 2'... in the card, in the "
             "embedded games and in the commented PGN (their Elo stays)."
    )
    card_group.add_argument(
        "--recurring-first",
        action="store_true",
        default=False,
        help="Positions to study of the first tab: the recurring errors (same position and move in two or more "
             "games) before the others. Off by default: with it the examples shown can change (contract of the "
             "card, paragraph 3.2 of the study)."
    )
    card_group.add_argument(
        "--no-commented-pgn",
        action="store_true",
        default=False,
        help="Do not write the PGN for the player next to the card (Games_<player>.pgn: his games with the clocks "
             "and a short comment only on the moves whose position is in the card, no engine traces)."
    )
    card_group.add_argument(
        "--no-evidence",
        action="store_true",
        default=False,
        help="Do not write the competitive profile: no Competitive Profile tab in the card, and none of its files "
             "next to it (evidence package Competitive_Profile_Evidence_<player>.json, the profile "
             "Competitive_Profile_<player>.json and its check, the data and the prompt of the psychological card "
             "Psychological_Card_Data_<player>.json and Psychological_Card_Prompt_<player>.txt)."
    )
    card_group.add_argument(
        "--card-version",
        type=str,
        default=None,
        help="Label of the version of the card written in its header and in the block card-meta (for instance v3; "
             "set by Flow 13 for every snapshot of the player database)."
    )
    card_group.add_argument(
        "--card-snapshot",
        type=str,
        default=None,
        metavar="JSON",
        help="Also write the numbers of the card (rows, factors, time rows, avatar weights) to this JSON file: "
             "the golden master of the non-regression test (verifica_scheda.py compares two of them)."
    )
    card_group.add_argument(
        "--clocks-from",
        type=str,
        default=None,
        metavar="ORIGINAL_PGN",
        help="Flow B only: copy the clock times ([%%clk] / [%%emt]) of the original games into a PGN annotated by "
             "an older version (which lost them), without running Flow A again. The annotated PGN is rewritten "
             "in place; the previous file is kept as <name>.pgn.bak."
    )

    # Workflow arguments
    parser.add_argument("--mode", choices=['analyze', 'generate'], default='analyze',
                        help="Operating mode: 'analyze' for raw PGN, 'generate' for annotated PGN.")
    parser.add_argument("--concurrency", type=int, default=1, 
                        help="Number of parallel processes for analysis.")
    
    # Player identification arguments
    parser.add_argument("--player-elo", type=int,
                        help="Player ELO for determining analysis schools (required for Flows A/B and I). "
                             "Flow K: the Elo whose band the games are taken from.")
    parser.add_argument("--player-name", type=str,
                        help="Name of the player to analyze (required for Flows A/B and I; Flow J: the player whose "
                             "repertoire is built, or 'all' for the book of all the players). Flow E: whose Elo is "
                             "updated after the adjudication: a player's name (his Elo only, game after game; the "
                             "opponents keep the Elo of the PGN) or 'both' (the Elo of both players of every game, "
                             "game after game). Without it the choice is automatic.")
    
    # New logging arguments
    parser.add_argument("--verbose", "-v", action="store_true",
                        help="Enable verbose output for debugging.")
    parser.add_argument("--log-file", 
                        help="Save logs to a specific file.")
    
    # Engine arguments
    parser.add_argument("--engine-path", default="alexander", 
                        help="Path to the chess engine executable.")
    parser.add_argument("--traits-ptr", default="traits.ptr", 
                        help="Path to the positional traits SQLite database (traits.ptr).")
    
    # Engine UCI options
    parser.add_argument("--threads", type=int, default=1,
                        help="Number of CPU threads to use for each engine instance.")
    parser.add_argument("--hash", type=int, default=16,
                        help="Hash table size in MB for each engine instance.")
    parser.add_argument("--syzygy-path", 
                        help="Path to Syzygy tablebases (optional).")
    parser.add_argument("--variety", choices=['Off', 'Psychological'], default='Off',
                        help="Variety mode: 'Psychological' for more permissive NAG style.")
    
    # Analysis parameters
    parser.add_argument("--time-per-move", type=int, default=1000,
                        help="Analysis time per evaluation in milliseconds (movetime).")
    
    # Output
    parser.add_argument("--output-avatar", default="avatar.avt", 
                        help="Path to the output avatar file.")
    parser.add_argument("--output-report", default="technical_report.html", 
                        help="Path to the technical report output.")
    
    parser.add_argument("--max-examples", type=int, default=5, 
                        help="Maximum number of example positions in the report.")
    parser.add_argument("--validate-output", action="store_true",
                    help="Validate the output annotated PGN format.")
    
    # CACHE ARGUMENTS
    parser.add_argument("--clear-cache", action="store_true",
                        help="Clear cache before processing")
    parser.add_argument("--cache-stats", action="store_true",
                        help="Show cache statistics and exit")
    parser.add_argument("--no-cache", action="store_true",
                        help="Disable cache usage")    
    parser.add_argument("--add-after-snapshot", action="store_true",
                        help="Flow B only: before generating, add to the annotated PGN the static snapshot of the "
                             "position after each move of the player (engine 'eval' only, no search; needs "
                             "--engine-path). It makes the avatar unbiased without running Flow A again.")
    parser.add_argument("--no-blunder-profile", action="store_true",
                        help="Flows A and B: do not calibrate the blunder profile of the avatar (where and how much "
                             "the player errs, by phase and Shashin zone, read by Alexander with Simulate human "
                             "blunders). By default it is calibrated, when the engine reads it: the errors of the "
                             "player come from the annotations, and the avatar plays a sample of his positions at "
                             "the time per move of the analysis.")
    parser.add_argument("--blunder-max-positions", type=int, default=None,
                        help="Flows A and B: positions of the player that the avatar plays to calibrate its blunder "
                             "profile, drawn at random from all the games, always the same for the same games "
                             "(default: 1000, or 25 per process with more than 40 processes; 0 = all). About 45 "
                             "minutes for 1000 positions at 2000 ms per move with 4 processes; the errors of the "
                             "player are always read from all his annotated moves.")
    parser.add_argument("--no-school", action="store_true",
                        help="Flows A and B: do not extract the chess school of the player (.ont file of Alexander 10, "
                             "option 'Chess School'): the engine then uses the base ontology. By default it is "
                             "extracted from the annotated games by a choice model: for each quiescent position with "
                             "the player to move, the static analysis of Alexander ('eval') gives the value of every legal "
                             "move and the facts of the positions it reaches, and "
                             "the principles are the conditions that make him prefer a move at equal engine value. "
                             "Without a school, the school of a previous run next to the avatar is removed (Flow G "
                             "would embed it).")
    parser.add_argument("--output-school", default=None, metavar="ONT",
                        help="Flows A and B: path of the chess school of the player (default: school_<name>.ont next "
                             "to the avatar).")
    parser.add_argument("--school-z", type=float, default=4.0,
                        help="Flows A and B: robust z (clustered by game) that every principle of the school must "
                             "reach (default: 4.0, about the Bonferroni bound for the thousands of candidates).")
    parser.add_argument("--school-max-decisions", type=int, default=30000,
                        help="Flows A and B: moves of the player used at most for the school (whole games drawn at "
                             "random, always the same; default: 30000; 0 = all).")
    # Accepted so that the command lines of the previous versions still work: the weights of the avatar come
    # from the annotations and are no longer tuned with the engine.
    parser.add_argument("--no-tune-avatar", action="store_true", help=argparse.SUPPRESS)
    parser.add_argument("--tune-avatar", action="store_true", help=argparse.SUPPRESS)
    parser.add_argument("--cache-dir", default=".alexander_cache",
                        help="Directory for cache files (default: .alexander_cache)")
    parser.add_argument("--output-annotated", default=None, metavar="PGN",
                        help="Flow A: path of the annotated PGN (default: <input>_annotated_<player>.pgn next to the "
                             "avatar, or in ./output)")
    parser.add_argument("--annotate-only", action="store_true",
                        help="Flow A: write only the annotated PGN (with GameID and provenance headers), no card and no "
                             "avatar. Used by Flow 13 to annotate only the new games of the player database.")
    
    # Flow 14 reuses the PGN (positional), --player-name, --input-school, --engine-path, --player-elo, --concurrency.
    flow_n = parser.add_argument_group('Chess School Annotator (Flow N / 14)')
    flow_n.add_argument('--flusso-n-school', action='store_true',
                        help="Flow N: the PGN database (annotated or not, also by Flows A, C, D) with, before each move "
                             "of the player (--player-name, as written in the database), the view of his chess school "
                             "(--input-school): the part of the static analysis of Alexander 10 ('eval', no search) "
                             "that the school writes. Without the player or the school the database is written as it "
                             "is.")
    flow_n.add_argument('--interactive-school', action='store_true',
                        help='Flow N: ask the database, the player, the school, the Elo and the output (the launchers).')
    flow_n.add_argument('--output-school-pgn', default=None, metavar='PGN',
                        help='Flow N: the database written (default: output/<database>_school_<player>.pgn).')

    # Flow 12 reuses --input-avt, declared for Flow G.
    flow_l = parser.add_argument_group('Offline Avatar Card (Flow L / 12)')
    flow_l.add_argument('--flusso-l-card', action='store_true', help='Package existing HTML + AVT as offline card.')
    flow_l.add_argument('--input-card', help='Technical HTML from A/B.')
    flow_l.add_argument('--output-card', help='New standalone HTML path.')
    flow_l.add_argument('--interactive-card', action='store_true', help='Prompt for input/output paths.')
    flow_l.add_argument('--card-engine-elo', type=int, default=None,
                        help='Elo of the avatar in the offline card (1320-3190, UCI_LimitStrength on). Default: the Elo of the '
                             'player written in the card by Flows A/B; needed for a card made before, without the Elo line.')
    flow_l.add_argument('--card-player-name', help='Display name if automatic recognition is unavailable.')
    flow_l.add_argument('--input-profile',
                        help='Competitive profile to put as a tab in the offline card of a card made before version 2.6.3 '
                             '(from 2.6.3 the card has it as its third tab, and it stays as it is): the JSON of the profile, '
                             'or text with the citations [E..]. Default: Competitive_Profile_<player>.json (or .md, .txt) next '
                             'to the card. It goes in only if it passes the check against the evidence package next to the '
                             'card (the one of verifica_profilo.py) and the package is the one of the card.')
    flow_l.add_argument('--no-card-profile', action='store_true',
                        help='Do not put the competitive profile in the offline card, even when a verified one is next to it.')
    flow_l.add_argument('--card-overwrite', action='store_true', help='Replace existing OUTPUT files, never inputs.')
    flow_l.add_argument('--input-pgn', help='Annotated PGN of the games of the card (Flow A output or the player database): '
                        'needed only for cards made before version 2.2, which do not embed their games. It gives the '
                        'game search, the game viewer and the analysis of their positions with the avatar.')
    flow_l.add_argument('--card-avatar-time', type=int, default=None, metavar='MS',
                        help="Time per move of the avatar's replies on the board, in milliseconds. Default: the time per "
                             "move of the analysis of the games, written in the card by Flows A/B (1000 for a card that "
                             "does not have it). The avatar plays as the player in a tournament game: his Elo, his "
                             "weights and his errors (Simulate human blunders).")

    return parser


def parse_args():
    """Parse command line arguments."""
    parser = create_arg_parser()
    return parser.parse_args()
