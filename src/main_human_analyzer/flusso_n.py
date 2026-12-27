# src/main_human_analyzer/flusso_n.py
"""
Flow N (14): the chess school of the player before each of his moves.

Input: a PGN database, annotated or not (also by Flows A, C and D: their comments, marks and variations stay as
they are), the chess school of a player (the .ont file of Alexander 10 that Flows A/B write next to the avatar)
and the name of the player as it is written in the database. Output: the same database where, before every move
of the player in the main line of his games, a comment gives the school's view of the position: the part of the
static analysis of Alexander ('eval': depth 0, no search, so no time per move) that the school writes, from
'>>> THE SCHOOL'S VIEW' to 'IN THE SCHOOL'S WORDS'. What is the same in every position (who formalised the
school, its description, its emphasis) is written once, before the first move of each of his games. The engine
runs as for the traces of the card (Flows A/B): strength limited to the Elo school of the player (UCI_Elo = top
of the school) and his chess school loaded; the Elo is --player-elo, or the median of his Elo in the database.

A position that is not quiescent (a check, a tactic or a threat pending) has no static analysis in Alexander
10, so no view: the move keeps the comments it had. The games of other players, and the whole database when the
player is not in it or there is no school (file not found, base ontology, no principle), are written as they
are, byte for byte. Running the flow on its own output replaces the views, it does not add them twice. At the
end a summary says how many moves got the view, and why the others did not.
"""
import codecs
import io
import logging
import math
import os
import re
import statistics
import threading
import time
from concurrent.futures import ThreadPoolExecutor
from dataclasses import dataclass, field
from typing import Callable, Dict, List, Optional, Tuple

import chess
import chess.pgn

from .general_utils import get_adjacent_schools
from .name_matching import abbreviated_name_matches
from .parser.parser_utils import player_name_matches
from .player_db import clean_name
from .player_school import is_base_school
from .trace_collector import _EvalEngine
from .trace_sections import QUIESCENT, SCHOOL_VIEW_TITLE, quiescence_status, school_view

logger = logging.getLogger(__name__)

MAX_WORKERS = 8                  # engine processes at most ('eval' takes milliseconds)
POSITIONS_PER_WORKER = 25        # fewer positions: fewer processes
CONSTANT_BLOCKS = ("EMPHASIS",)  # blocks of the view that are the same in every position (with its intro)
_TAG_LINE = re.compile(r'^\[([A-Za-z0-9_]+)\s+"(.*)"\]\s*$')
_SCHOOL_LINE = re.compile(r'^\s*school\s+"([^"]*)"', re.M)
_PRINCIPLE_LINE = re.compile(r'^\s*principle\s+\S+', re.M)


class FlowNError(Exception):
    """A problem of the inputs or of the engine: nothing is written."""


# --------------------------------------------------------------------------------------------------------------
# The database as it is written
# --------------------------------------------------------------------------------------------------------------
@dataclass
class Database:
    text: str                    # the whole file, decoded
    encoding: str                # 'utf-8' or 'latin-1' (any other byte: round trip without loss)
    bom: bool
    newline: str                 # '\r\n' when the file uses it, '\n' otherwise
    chunks: List[str]            # the games as they are written (the first may be text before any game)


def read_database(path: str) -> Database:
    raw = open(path, "rb").read()
    bom = raw.startswith(codecs.BOM_UTF8)
    try:
        text, encoding = raw.decode("utf-8-sig"), "utf-8"
    except UnicodeDecodeError:
        # ChessBase and other Windows programs: cp1252. latin-1 reads every byte and writes it back as it was
        text, encoding = raw.decode("latin-1"), "latin-1"
    newline = "\r\n" if "\r\n" in text[:200000] else "\n"
    return Database(text, encoding, bom, newline, split_games(text))


def split_games(text: str) -> List[str]:
    """The games of a PGN as they are written, each with the blank lines after it: a game starts at a tag line
    that follows the moves of the previous game, after a blank line or with the tag Event."""
    chunks: List[str] = []
    current: List[str] = []
    in_moves = previous_blank = False
    for line in text.splitlines(keepends=True):
        stripped = line.strip()
        tag = _TAG_LINE.match(stripped)
        if tag and in_moves and (previous_blank or tag.group(1) == "Event"):
            chunks.append("".join(current))
            current, in_moves = [], False
        if stripped and not tag:
            in_moves = True
        current.append(line)
        previous_blank = not stripped
    if current:
        chunks.append("".join(current))
    return chunks


def write_database(path: str, db: Database, chunks: List[str]) -> None:
    data = "".join(chunks).encode(db.encoding, errors="replace")
    if db.bom:
        data = codecs.BOM_UTF8 + data
    folder = os.path.dirname(os.path.abspath(path))
    os.makedirs(folder, exist_ok=True)
    temporary = path + ".tmp"
    with open(temporary, "wb") as handle:
        handle.write(data)
    os.replace(temporary, path)


# --------------------------------------------------------------------------------------------------------------
# The school and the player
# --------------------------------------------------------------------------------------------------------------
def read_school(path: Optional[str]) -> Tuple[Optional[str], int, str]:
    """(name of the school, number of its principles, why there is no school): no name when the file is not
    there, is the base ontology or has no principle."""
    if not path or is_base_school(path):
        return None, 0, "no chess school given (the base ontology has no view of its own)"
    if not os.path.isfile(path):
        return None, 0, f"the chess school {path} does not exist"
    text = open(path, encoding="utf-8", errors="replace").read()
    principles = len(_PRINCIPLE_LINE.findall(text))
    name = _SCHOOL_LINE.search(text)
    if not principles:
        return None, 0, f"the chess school {path} has no principle"
    return (name.group(1) if name else os.path.basename(path)), principles, ""


def is_player(tag_value: str, player: str) -> bool:
    """The player of a game is the one of the flow: the name as written in the database, or the same name
    written otherwise ('Rossi, Mario', 'Rossi,M', 'Mario Rossi'), as Flow A recognises him."""
    return bool(tag_value) and (player_name_matches(tag_value, player) or abbreviated_name_matches(tag_value, player))


def player_colors(game: chess.pgn.Game, player: str) -> List[chess.Color]:
    return [color for color, tag in ((chess.WHITE, "White"), (chess.BLACK, "Black"))
            if is_player(game.headers.get(tag, ""), player)]


def player_elo(games: List[Tuple[chess.pgn.Game, List[chess.Color]]]) -> Optional[int]:
    """The median of the Elo of the player in his games (0 and missing values left out)."""
    values = []
    for game, colors in games:
        for color in colors:
            text = game.headers.get("WhiteElo" if color == chess.WHITE else "BlackElo", "")
            if text.strip().isdigit() and int(text) > 0:
                values.append(int(text))
    return int(statistics.median(values)) if values else None


def engine_options(school_path: str, elo: Optional[int]) -> Dict[str, object]:
    """The settings of the traces of the card (Flows A/B): strength limited to the Elo school of the player,
    his chess school loaded; 'eval' uses neither threads nor hash."""
    options: Dict[str, object] = {"Threads": 1, "Hash": 16, "Chess School": os.path.abspath(school_path)}
    if elo:
        school = get_adjacent_schools(elo)["current"]
        options.update(UCI_LimitStrength="true", UCI_Elo=max(1320, min(3190, school["elo_max"])))
    return options


# --------------------------------------------------------------------------------------------------------------
# The view and where it goes
# --------------------------------------------------------------------------------------------------------------
def view_parts(view: str) -> Tuple[str, List[str]]:
    """(what is the same in every position: the title, the lines that present the school and its emphasis;
    what the position says: the title and the other blocks). The engine writes the presentation right after the
    title and separates the blocks with a blank line; the lines stay as it writes them, without the blank ones."""
    lines = [line.rstrip() for line in view.split("\n")]
    title = lines[0].strip()
    groups: List[List[str]] = []
    current: List[str] = []
    for line in lines[1:]:
        if line.strip():
            current.append(line)
        elif current:
            groups.append(current)
            current = []
    if current:
        groups.append(current)
    constant, moving = [title], [title]
    for number, group in enumerate(groups):
        fixed = number == 0 or any(group[0].startswith(name) for name in CONSTANT_BLOCKS)
        (constant if fixed else moving).extend(group)
    return "\n".join(constant), moving if len(moving) > 1 else []


def without_view(comment: str) -> str:
    """A comment without the view written by a previous run (from its title to the end: the view is always the
    last thing before the move)."""
    at = comment.find(SCHOOL_VIEW_TITLE)
    return comment if at < 0 else comment[:at].rstrip()


def joined(first: str, second: str) -> str:
    return "\n".join(part for part in (first.strip(), second.strip()) if part)


# --------------------------------------------------------------------------------------------------------------
# The engine
# --------------------------------------------------------------------------------------------------------------
def evaluate(engine_path: str, options: Dict[str, object], fens: List[str], concurrency: int,
             progress: Optional[Callable[[int, int], None]] = None) -> Tuple[Dict[str, str], str, int]:
    """The output of 'eval' of every position: ({fen: output}, name of the engine, positions that failed).
    One engine process per worker; a position that fails is tried again with a new process."""
    workers = max(1, min(int(concurrency or 1), MAX_WORKERS, int(math.ceil(len(fens) / POSITIONS_PER_WORKER)) or 1))
    chunks = [fens[i::workers] for i in range(workers)]
    results: Dict[str, str] = {}
    lock = threading.Lock()
    done = [0]
    names: List[str] = []

    def work(chunk: List[str]) -> int:
        failed = 0
        try:
            engine = _EvalEngine(engine_path, options)
        except Exception as error:
            logger.warning("Flow N: an engine process does not start (%s): %d positions without a view.", error,
                           len(chunk))
            return len(chunk)
        with lock:
            names.append(engine.name)
        try:
            for position, fen in enumerate(chunk):
                output = None
                for _ in range(2):
                    try:
                        output = engine.trace(fen)
                        break
                    except Exception as error:                       # timeout or crash: a new process
                        logger.debug("eval of %s: %s", fen, error)
                        engine.quit()
                        try:
                            engine = _EvalEngine(engine_path, options)
                        except Exception as restart_error:
                            logger.warning("Flow N: the engine does not start again (%s): %d positions without "
                                           "a view.", restart_error, len(chunk) - position)
                            return failed + len(chunk) - position
                with lock:
                    if output is None:
                        failed += 1
                    else:
                        results[fen] = output
                    done[0] += 1
                    if progress:
                        progress(done[0], len(fens))
        finally:
            engine.quit()
        return failed

    with ThreadPoolExecutor(max_workers=workers) as pool:
        failed = sum(pool.map(work, chunks))
    return results, (names[0] if names else ""), failed


def check_engine(engine_path: str, options: Dict[str, object]) -> str:
    """The name of the engine; FlowNError when it does not start or has no chess school (before Alexander 10)."""
    if not engine_path or not os.path.isfile(engine_path):
        raise FlowNError(f"engine not found: {engine_path} (Alexander 10, --engine-path)")
    try:
        engine = _EvalEngine(engine_path, options)
    except Exception as error:
        raise FlowNError(f"the engine {engine_path} does not start: {error}")
    try:
        if "Chess School" not in engine.supported:
            raise FlowNError(f"{engine.name or engine_path} has no chess school (option 'Chess School'): "
                             "Alexander 10 is needed")
        return engine.name
    finally:
        engine.quit()


# --------------------------------------------------------------------------------------------------------------
# The games of the player and the summary
# --------------------------------------------------------------------------------------------------------------
@dataclass
class PlayerGame:
    number: int                                   # position of the game in the database (from 1)
    chunk: int                                    # its text in Database.chunks
    game: chess.pgn.Game
    colors: List[chess.Color]
    moves: List[Tuple[chess.pgn.ChildNode, str]] = field(default_factory=list)   # his moves, FEN before them
    views: int = 0
    no_view: int = 0


def summary_text(player: str, school_name: str, principles: int, school_path: str, db_path: str, out_path: str,
                 engine: str, elo: Optional[int], elo_source: str, games: List[PlayerGame], total_games: int,
                 positions: int, failed: int) -> str:
    moves = sum(len(g.moves) for g in games)
    views = sum(g.views for g in games)
    no_view = sum(g.no_view for g in games)
    lines = [f"Flow N: the chess school {school_name} ({principles} principles, {school_path}) before the moves of "
             f"{player}.",
             f"Database: {db_path} ({total_games} games, {len(games)} of the player). Written: {out_path}",
             f"Engine: {engine}, 'eval' only (static analysis, no search)"
             + (f", strength limited to the Elo school of {elo} ({elo_source})." if elo else ", full strength (no Elo)."),
             f"The school's view before {views} of the {moves} moves of the player ({positions} different positions)."
             + (f" {no_view} {'move has' if no_view == 1 else 'moves have'} no view: tactical moments (a check, a "
                "tactic or a threat pending), where Alexander 10 gives no static analysis." if no_view else "")
             + (f" {failed} positions could not be evaluated." if failed else "")]
    return "\n".join(lines) + "\n"


# --------------------------------------------------------------------------------------------------------------
# The flow
# --------------------------------------------------------------------------------------------------------------
def default_output(db_path: str, player: str) -> str:
    stem = os.path.splitext(os.path.basename(db_path))[0]
    return os.path.join("output", f"{stem}_school_{clean_name(player)}.pgn")


def annotate_database(db_path: str, school_path: Optional[str], player: str, engine_path: str, out_path: str,
                      elo: Optional[int] = None, concurrency: int = 1) -> Dict:
    """The flow. Returns what was done ('status': 'annotated' or 'unchanged', 'reason', counts); FlowNError
    for a problem of the inputs or of the engine (nothing written)."""
    if not db_path or not os.path.isfile(db_path):
        raise FlowNError(f"database not found: {db_path}")
    if os.path.abspath(out_path) == os.path.abspath(db_path):
        raise FlowNError("the output must be another file: the database given is never overwritten")
    db = read_database(db_path)
    school_name, principles, why = read_school(school_path)

    games: List[PlayerGame] = []
    total = broken = 0
    if school_name:
        for index, chunk in enumerate(db.chunks):
            if not any(_TAG_LINE.match(line.strip()) for line in chunk.splitlines()):
                continue                                              # text before the first game
            game = chess.pgn.read_game(io.StringIO(chunk))
            if game is None:
                continue
            total += 1
            colors = player_colors(game, player)
            if not colors:
                continue
            if game.errors:                                           # never rewrite a game read with errors
                broken += 1
                logger.warning("Game %d (%s): not read without errors, written as it is.", total,
                               game.headers.get("Event", "?"))
                continue
            games.append(PlayerGame(total, index, game, colors))
        if not games:
            why = f"{player} is not in the database" + (f" (or only in {broken} games read with errors)" if broken else "")

    if not school_name or not games:
        write_database(out_path, db, db.chunks)
        logger.warning("Flow N: %s: the database is written as it is (%s).", why, out_path)
        return {"status": "unchanged", "reason": why, "output": out_path}

    if elo:
        elo_source = "--player-elo"
    else:
        elo = player_elo([(g.game, g.colors) for g in games])
        elo_source = "the median of his Elo in the database" if elo else ""
    options = engine_options(school_path, elo)
    engine_name = check_engine(engine_path, options)

    # His moves in the main line, and the position before each of them
    for g in games:
        board = g.game.board()
        for node in g.game.mainline():
            if board.turn in g.colors:
                g.moves.append((node, board.fen()))
            board.push(node.move)
    fens = list(dict.fromkeys(fen for g in games for _, fen in g.moves))
    logger.info("Flow N: %d games of %s, %d moves, %d different positions; engine %s (%s), %d process(es).",
                len(games), player, sum(len(g.moves) for g in games), len(fens), engine_name,
                f"UCI_Elo {options['UCI_Elo']}" if "UCI_Elo" in options else "full strength", max(1, concurrency))
    step = max(200, len(fens) // 10)
    started = time.time()

    def progress(done: int, count: int) -> None:
        if done % step == 0 or done == count:
            logger.info("Flow N: %d/%d positions (%.0f s)", done, count, time.time() - started)

    outputs, _, failed = evaluate(engine_path, options, fens, concurrency, progress)
    views = {fen: school_view(output) for fen, output in outputs.items()}
    quiet = [fen for fen, output in outputs.items() if quiescence_status(output) == QUIESCENT]
    if quiet and not any(views.values()):
        raise FlowNError(f"{engine_name} gave no view of the school in {len(quiet)} quiescent positions: "
                         f"it did not read {school_path} (look at the file, or try it with 'setoption name Chess "
                         f"School value <file>' and 'eval')")

    # The views in the games: once what does not change, then before each of his moves
    chunks = list(db.chunks)
    for g in games:
        game = g.game
        game.comment = without_view(game.comment)
        for node in game.mainline():
            node.comment = without_view(node.comment)
            node.starting_comment = without_view(node.starting_comment)
        header = ""
        for node, fen in g.moves:
            view = views.get(fen, "")
            if not view:
                g.no_view += 1
                continue
            constant, moving = view_parts(view)
            header = header or constant
            g.views += 1
            node.starting_comment = joined(node.starting_comment, "\n".join(moving))
        if header:
            game.comment = joined(game.comment, header)
        exporter = chess.pgn.StringExporter(headers=True, variations=True, comments=True)
        text = game.accept(exporter).rstrip("\n") + "\n\n"
        chunks[g.chunk] = text.replace("\n", db.newline) if db.newline != "\n" else text
    write_database(out_path, db, chunks)

    summary = summary_text(player, school_name, principles, school_path, db_path, out_path, engine_name, elo,
                           elo_source, games, total, len(fens), failed)
    logger.debug(summary.rstrip())
    return {"status": "annotated", "output": out_path, "games": len(games),
            "moves": sum(len(g.moves) for g in games), "views": sum(g.views for g in games),
            "no_view": sum(g.no_view for g in games), "failed": failed, "elo": elo, "summary": summary}


def _ask(text: str, default: str = "") -> str:
    answer = input(text).strip().strip('"')
    return answer or default


def run_flusso_n(args) -> int:
    """Flow N from the command line (or from the launchers, with --interactive-school)."""
    db_path = getattr(args, "pgn_file", "") or ""
    player = getattr(args, "player_name", None) or ""
    school_path = getattr(args, "input_school", None)
    engine_path = getattr(args, "engine_path", "") or ""
    out_path = getattr(args, "output_school_pgn", None)
    elo = getattr(args, "player_elo", None)
    concurrency = getattr(args, "concurrency", 1) or 1
    try:
        if getattr(args, "interactive_school", False):
            db_path = _ask("PGN database (annotated or not, e.g. by Flows A, C, D): ", db_path)
            player = _ask("Player, as written in the database (e.g. Rossi, Mario): ", player)
            guess = os.path.join("output", f"school_{clean_name(player)}.ont")
            school_path = _ask(f"Chess school of the player (.ont) [Enter = {school_path or guess}]: ",
                               school_path or guess)
            if not os.path.isfile(engine_path):
                engine_path = _ask("Alexander 10 (path of the engine): ", engine_path)
            answer = _ask("Elo of the player [Enter = from the database]: ")
            elo = int(answer) if answer.isdigit() else elo
            out_path = _ask(f"Output PGN [Enter = {out_path or default_output(db_path, player)}]: ", out_path or "")
        if not player:
            raise FlowNError("the player is needed (--player-name, as written in the database)")
        out_path = out_path or default_output(db_path, player)
        result = annotate_database(db_path, school_path, player, engine_path, out_path, elo, concurrency)
    except FlowNError as error:
        logger.error("Flow N: %s", error)
        return 1
    except ValueError as error:
        logger.error("Flow N: %s", error)
        return 1
    if result["status"] == "unchanged":
        print(f"[INFO] Database written as it is: {result['reason']}. {result['output']}")
        return 0
    print(result["summary"], end="")
    print(f"[OK] {result['views']} views in {result['games']} games: {result['output']}")
    return 0
