"""
Flow N (14): the view of the chess school of the player before each of his moves, with a fake Alexander 10
(a script that answers 'eval' with a school's view naming the position).
"""
import io
import os
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "src"))

import chess          # noqa: E402
import chess.pgn      # noqa: E402

from main_human_analyzer import flusso_n as fn                                    # noqa: E402
from main_human_analyzer.trace_sections import school_view                        # noqa: E402

DATA = ROOT / "tests" / "data" / "alexander10"

# The fake engine: the options it receives go to options.log next to it; the positions listed in tactical.txt
# are not quiescent; the others get a verdict and, with a school loaded, the school's view of the position.
FAKE_ENGINE = r'''
import os, sys
HERE = os.path.dirname(os.path.abspath(__file__))
WITH_SCHOOL = "NO_SCHOOL" not in open(os.path.abspath(__file__)).read().split("#" + "FLAGS")[-1]
tactical = set()
if os.path.exists(os.path.join(HERE, "tactical.txt")):
    tactical = {line.strip() for line in open(os.path.join(HERE, "tactical.txt")) if line.strip()}
school, fen = None, ""
log = open(os.path.join(HERE, "options.log"), "a")
for line in sys.stdin:
    command = line.strip()
    if command == "uci":
        print("id name Alexander 10 (fake)")
        for option in ("Threads type spin default 1 min 1 max 512", "Hash type spin default 16 min 1 max 1024",
                       "UCI_LimitStrength type check default false", "UCI_Elo type spin default 3190 min 1320 max 3190"):
            print("option name " + option)
        if WITH_SCHOOL:
            print("option name Chess School type string default base")
        print("uciok", flush=True)
    elif command.startswith("setoption name "):
        name, _, value = command[len("setoption name "):].partition(" value ")
        log.write(name + "=" + value + "\n"); log.flush()
        if name == "Chess School" and value not in ("", "base"):
            text = open(value, encoding="utf-8").read()
            school = text.split('school', 1)[1].split('"')[1] if 'principle' in text else None
    elif command.startswith("position fen "):
        fen = command[len("position fen "):]
    elif command == "eval":
        print("================================================================")
        if " ".join(fen.split()[:4]) in tactical:
            print(">>> QUIESCENCE: NOT QUIESCENT <<<")
            print("  - White threatens, if it were its move: e1e2, winning 100 cp of material.")
            print("STATIC ANALYSIS HAS NO MEANING HERE, so it is not produced: the school's view too.")
            print("================================================================")
        else:
            print(">>> QUIESCENCE: QUIESCENT <<<")
            print("================================================================")
            print(">>> COMPLETE HUMAN EVALUATION (The Master's Verdict) <<<")
            print("Seen from the side to move.")
            print("OVERALL EVALUATION:")
            print("Balanced.")
            if school:
                print("================================================================")
                print(">>> THE SCHOOL'S VIEW: " + school + " <<<")
                print("Formalised by a test author.")
                print("A school for the tests.")
                print("Static analysis (depth 0) of the position as this school sees it.")
                print("")
                print("EMPHASIS (weight of the concepts, middlegame/endgame):")
                print("  Mobility 110%/105%.")
                print("")
                print("HOW THE SCHOOL READS THE POSITION:")
                print("  - The reading of " + " ".join(fen.split()[:4]) + ".")
                print("")
                print("PRINCIPLES OF THE SCHOOL THAT APPLY:")
                print("  - You +10 cp  [T-001] A principle of the school.")
                print("      (test games, choice model: z=5.0)")
                print("")
                print("IN THE SCHOOL'S WORDS: its principles favour you, 10 cp.")
            print("================================================================")
            print("")
            print("################################################################")
            print("####            TECHNICAL PARAMETERS AND DETAILS            ####")
            print("################################################################")
            print("Final evaluation: 0")
        sys.stdout.flush()
    elif command == "isready":
        print("readyok", flush=True)
    elif command == "quit":
        break
#FLAGS
'''

SCHOOL = '''school      "Rossi, Mario"
extends     base
author      "a test author"

principle ROSS-001
  name     "A principle of the school"
  concept  Mobility
  score    10cp 10cp
end
'''

GAMES = '''[Event "Club"]
[Site "?"]
[Date "2025.03.01"]
[Round "1"]
[White "Rossi, Mario"]
[Black "Bianchi, Luca"]
[Result "1-0"]
[WhiteElo "1850"]
[BlackElo "1700"]

{ Story of the game } 1. e4 { (Eval: +0.30) } $1 ( 1. d4 { another opening } d5 ) 1... e5 { Theory. }
2. Nf3 { [%clk 1:29:30] Good. } 2... Nc6 { pre-comment of 3. Bb5 } 3. Bb5 $3 a6 4. Ba4 Nf6 1-0

[Event "Club"]
[Site "?"]
[Date "2025.03.02"]
[Round "2"]
[White "Verdi, Paolo"]
[Black "Neri, Anna"]
[Result "0-1"]

1. d4 d5 2. c4 0-1

[Event "Club"]
[Site "?"]
[Date "2025.03.03"]
[Round "3"]
[White "Gialli, Pietro"]
[Black "Rossi,M"]
[Result "1/2-1/2"]
[WhiteElo "2000"]
[BlackElo "1950"]

1. e4 c5 $4 2. Nf3 d6 $2 3. d4 1/2-1/2

'''


def games_of(path: Path):
    out = []
    with open(path, encoding="utf-8") as handle:
        while True:
            game = chess.pgn.read_game(handle)
            if game is None:
                return out
            out.append(game)


def comment_before(node) -> str:
    """The text written before the move of a node: the comment of the previous node (of the game for the first
    move), and its own starting comment."""
    return node.parent.comment + " " + node.starting_comment


@unittest.skipIf(os.name == "nt", "POSIX: the fake engine is a script with a shebang")
class FlowNTest(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.d = Path(temp.name)
        self.engine = self.engine_script("alexander")
        self.school = self.d / "school_Rossi__Mario.ont"
        self.school.write_text(SCHOOL, encoding="utf-8")
        self.db = self.d / "games.pgn"
        self.db.write_text(GAMES, encoding="utf-8")
        self.out = self.d / "out" / "games_school.pgn"

    def engine_script(self, name: str, with_school: bool = True) -> Path:
        path = self.d / name
        path.write_text("#!" + sys.executable + "\n" + FAKE_ENGINE + ("" if with_school else "# NO_SCHOOL\n"),
                        encoding="utf-8")
        path.chmod(0o755)
        return path

    def run_flow(self, db=None, school=None, player="Rossi, Mario", out=None, elo=None):
        return fn.annotate_database(str(db or self.db), str(school or self.school), player, str(self.engine),
                                    str(out or self.out), elo, 2)

    def options(self):
        return (self.d / "options.log").read_text(encoding="utf-8").splitlines()

    def test_the_view_before_each_move_of_the_player_only(self):
        result = self.run_flow()
        self.assertEqual(result["status"], "annotated")
        first, other, third = games_of(self.out)
        # the game of Rossi with White: what does not change once, before the first move, after the story
        self.assertTrue(first.comment.startswith("Story of the game"))
        self.assertEqual(first.comment.count("Formalised by a test author."), 1)
        self.assertEqual(first.comment.count("EMPHASIS"), 1)
        board = first.board()
        views = 0
        for node in first.mainline():
            before = comment_before(node)
            if board.turn == chess.WHITE:
                self.assertIn("The reading of " + " ".join(board.fen().split()[:4]) + ".", before, node.move)
                self.assertIn("HOW THE SCHOOL READS THE POSITION:", before)
                views += 1
            else:
                self.assertNotIn("THE SCHOOL'S VIEW", node.parent.comment, node.move)
            board.push(node.move)
        self.assertEqual(views, 4)
        # what the database had stays: comments, marks, variations, clocks
        self.assertIn(chess.pgn.NAG_GOOD_MOVE, first.next().nags)
        self.assertEqual(first.variations[1].move, chess.Move.from_uci("d2d4"))
        text = self.out.read_text(encoding="utf-8")
        for kept in ("{ (Eval: +0.30) }", "[%clk 1:29:30] Good.", "pre-comment of 3. Bb5", "Theory."):
            self.assertIn(kept, text)
        # the views come after the comment that was before the move
        self.assertLess(text.index("pre-comment of 3. Bb5"), text.index("The reading of r1bqkbnr/pppp1ppp/2n5/4p3"))
        # the games of the others as they were, byte for byte; the player written otherwise is recognized
        self.assertIn(GAMES.split("\n\n")[2] + "\n\n" + GAMES.split("\n\n")[3], text)
        self.assertNotIn("THE SCHOOL'S VIEW", str(other))
        self.assertIn("THE SCHOOL'S VIEW", str(third))
        self.assertEqual((result["games"], result["moves"], result["views"]), (2, 6, 6))
        self.assertIn("The school's view before 6 of the 6 moves of the player", result["summary"])

    def test_a_tactical_moment_has_no_view(self):
        board = chess.Board()
        board.push_san("e4"), board.push_san("e5")
        (self.d / "tactical.txt").write_text(" ".join(board.fen().split()[:4]) + "\n", encoding="utf-8")
        result = self.run_flow()
        self.assertEqual((result["views"], result["no_view"]), (5, 1))
        self.assertIn("1 move has no view: tactical moments", result["summary"])
        first = games_of(self.out)[0]
        second_move = first.next().next().next()                     # 2. Nf3
        self.assertNotIn("THE SCHOOL'S VIEW", comment_before(second_move))
        self.assertIn("Theory.", comment_before(second_move))

    def test_a_second_run_replaces_the_views(self):
        self.run_flow()
        again = self.d / "again.pgn"
        self.run_flow(db=self.out, out=again)
        self.assertEqual(again.read_bytes(), self.out.read_bytes())

    def test_without_the_player_or_the_school_the_database_as_it_is(self):
        empty = self.d / "empty.ont"
        empty.write_text('school "Rossi, Mario"\nextends base\n', encoding="utf-8")
        for player, school, why in (("Verdi, Giuseppe", self.school, "is not in the database"),
                                    ("Rossi, Mario", self.d / "missing.ont", "does not exist"),
                                    ("Rossi, Mario", "base", "no chess school"),
                                    ("Rossi, Mario", empty, "has no principle")):
            result = self.run_flow(player=player, school=school)
            self.assertEqual(result["status"], "unchanged")
            self.assertIn(why, result["reason"])
            self.assertEqual(self.out.read_bytes(), self.db.read_bytes(), why)
        self.assertFalse((self.d / "options.log").exists())           # the engine was never started

    def test_line_ends_and_encoding_of_the_database_kept(self):
        raw = GAMES.replace("Neri, Anna", "M\xfcller, Anna").replace("\n", "\r\n").encode("latin-1")
        db = self.d / "windows.pgn"
        db.write_bytes(raw)
        self.run_flow(db=db)
        written = self.out.read_bytes()
        other = raw.split(b"\r\n\r\n")
        self.assertIn(other[2] + b"\r\n\r\n" + other[3], written)    # the other game, byte for byte
        self.assertIn(b"M\xfcller", written)
        self.assertNotIn(b"\n", written.replace(b"\r\n", b""))       # only CRLF line ends
        self.assertIn(b"THE SCHOOL'S VIEW", written)

    def test_strength_limited_to_the_elo_school_of_the_player(self):
        self.run_flow()
        options = self.options()
        self.assertIn("Chess School=" + str(self.school.resolve()), options)
        self.assertIn("UCI_LimitStrength=true", options)
        self.assertIn("UCI_Elo=1999", options)                         # median of 1850 and 1950: beginner school
        (self.d / "options.log").unlink()
        self.run_flow(elo=2300)
        self.assertIn("UCI_Elo=2399", self.options())                 # advanced school

    def test_an_engine_without_the_chess_school_writes_nothing(self):
        self.engine = self.engine_script("older", with_school=False)
        with self.assertRaises(fn.FlowNError) as raised:
            self.run_flow()
        self.assertIn("Alexander 10 is needed", str(raised.exception))
        self.assertFalse(self.out.exists())
        with self.assertRaises(fn.FlowNError):
            self.run_flow(out=self.db)                                 # never over the database given


class SchoolViewTest(unittest.TestCase):
    def test_the_view_in_the_output_of_eval(self):
        view = school_view((DATA / "eval_school.txt").read_text(encoding="utf-8"))
        self.assertTrue(view.startswith(">>> THE SCHOOL'S VIEW: Capablanca <<<"))
        self.assertTrue(view.splitlines()[-1].startswith("IN THE SCHOOL'S WORDS:"))
        self.assertNotIn("=====", view)
        self.assertNotIn("TECHNICAL PARAMETERS", view)
        self.assertEqual(school_view((DATA / "eval_nq.txt").read_text(encoding="utf-8")), "")
        self.assertEqual(school_view((DATA / "eval_start.txt").read_text(encoding="utf-8")), "")   # no school

    def test_what_changes_and_what_does_not(self):
        view = school_view((DATA / "eval_school.txt").read_text(encoding="utf-8"))
        constant, moving = fn.view_parts(view)
        self.assertIn("Formalised by Alexander developers", constant)
        self.assertIn("EMPHASIS (weight of the concepts, middlegame/endgame):", constant)
        self.assertEqual(moving[0], ">>> THE SCHOOL'S VIEW: Capablanca <<<")
        self.assertTrue(any(line.startswith("HOW THE SCHOOL READS THE POSITION:") for line in moving))
        self.assertTrue(moving[-1].startswith("IN THE SCHOOL'S WORDS:"))
        self.assertFalse(any("EMPHASIS" in line or "Formalised" in line for line in moving))
        self.assertEqual(fn.without_view("Theory. >>> THE SCHOOL'S VIEW: X <<<\nHOW ..."), "Theory.")

    def test_the_games_as_they_are_written(self):
        text = '[Event "A"]\n[White "x"]\n\n1. e4 *\n\n[Event "B"]\n[White "y"]\n\n{ [%clk 0:01:00] }\n1. d4 *\n'
        chunks = fn.split_games(text)
        self.assertEqual(len(chunks), 2)
        self.assertEqual("".join(chunks), text)
        self.assertTrue(chunks[1].startswith('[Event "B"]'))


if __name__ == "__main__":
    unittest.main()
