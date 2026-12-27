# src/main_human_analyzer/trace_sections.py
"""
The two parts of the output of the UCI command 'eval' (static evaluation, no search).

From Alexander 9 and ShashChess 42 the output of 'eval' has two parts:

1. The Master's Verdict ('OVERALL EVALUATION' ... 'IN A NUTSHELL'): the position explained in
   plain language. It is the part shown to the player, in the card.
2. 'TECHNICAL PARAMETERS AND DETAILS': the data behind the verdict. It is essentially the trace
   of the previous versions (Alexander 8.2, ShashChess 41.2), with new blocks added among its
   sections: the 'ADVANCED ... MODULES' and the evaluation matrix of Alexander, its
   counterfactual analysis (plans), the strategic synthesis and the advanced modules of ShashChess.

The internal computations (compact trace of the annotated PGN and so the card and the avatar,
the after-move snapshot, Flows C and D) read the LEGACY trace: the technical part without the
blocks added by the new versions, i.e. the text their parsers were written for. In check the new
engines print the whole analysis anyway, marking the static values as indicative only: the
legacy trace is then the old 'Final evaluation: none (in check)', so that, as before, the moves
in check stay out of the tables built from the trace.

The output of an older engine (no verdict) is already the legacy trace: it is kept as it is, and
the card shows it whole, as before.

From Alexander 10 and ShashChess 43.1 the output opens with the QUIESCENCE block
('>>> QUIESCENCE: QUIESCENT | NOT QUIESCENT | TERMINAL <<<'): a static analysis describes a
position only if nothing is pending on the board (no check, no tactic of the side to move, no
threat of the opponent). Only a quiescent position gets the verdict and the technical part; for
the others the engine prints the block and the details of the quiescence search only. Their legacy
trace is a one-line marker, like the one of the moves in check (NOT_QUIESCENT_TRACE, IN_CHECK_TRACE,
TERMINAL_TRACE): the static analysis does not appear anywhere (annotations, card, statistics,
avatar), and the moves stay out of the tables built from the trace.
"""
import re
from typing import Optional, Tuple

TECHNICAL_BANNER = "TECHNICAL PARAMETERS AND DETAILS"
IN_CHECK_TRACE = "Final evaluation: none (in check)"
NOT_QUIESCENT_TRACE = "Final evaluation: none (not quiescent)"
TERMINAL_TRACE = "Final evaluation: none (game over)"
# Legacy traces without a static analysis (no term table: the moves stay out of the tables)
NO_STATIC_TRACES = (IN_CHECK_TRACE, NOT_QUIESCENT_TRACE, TERMINAL_TRACE)

QUIESCENT, NOT_QUIESCENT, TERMINAL = "QUIESCENT", "NOT QUIESCENT", "TERMINAL"
_QUIESCENCE_LINE = re.compile(r'^>>> QUIESCENCE: (QUIESCENT|NOT QUIESCENT|TERMINAL) <<<\s*$', re.M)

_VERDICT_HEADER = "COMPLETE HUMAN EVALUATION"            # ">>> COMPLETE HUMAN EVALUATION (The Master's Verdict) <<<"
_IN_CHECK_MARKER = "is in check: static values below are indicative only"
_SEPARATOR = re.compile(r'^={64}$')                       # opens every block added by the new versions
_BLOCK_TITLE = re.compile(r'^={3}\s.*\s={3}$')            # "=== ADVANCED KNIGHT MODULES ==="
# Alexander 10, ShashChess 43.1: the details of the quiescence search, first block of the technical part
_QUIESCENCE_TITLE = re.compile(r'^=== QUIESCENCE ANALYSIS: .* ===$')
_QUIESCENCE_ROW = re.compile(r'^  (?:Side to move: |\(P \d|\d\. )|^     - ')
# Row of the per-element table of Alexander, the first line of every module: "     Material |    45    72    59 |"
_TERM_ROW = re.compile(r'^\s*[A-Za-z][A-Za-z ]*\|\s*-?\d+\s+-?\d+\s+-?\d+\s*\|\s*$')
# The other lines that open a module of the older trace (Alexander)
_MODULE_STARTS = ("FINAL SUMMARY", "Legal moves sorted by static activity", "Best move:")


def _lines(trace: str):
    return trace.replace('\r\n', '\n').replace('\r', '\n').split('\n')


def _trim(lines) -> str:
    """The lines without blank lines at the two ends and without trailing blanks."""
    lines = [line.rstrip() for line in lines]
    while lines and not lines[0]:
        lines.pop(0)
    while lines and not lines[-1]:
        lines.pop()
    return "\n".join(lines)


def has_verdict(trace: str) -> bool:
    """True for the output of an engine with the Master's Verdict (Alexander 9, ShashChess 42)."""
    return bool(trace) and TECHNICAL_BANNER in trace


def split_trace(trace: str) -> Tuple[str, str]:
    """
    (part before the banner 'TECHNICAL PARAMETERS AND DETAILS', part after it). For the output
    of an older engine, without the banner: ('', the whole output).
    """
    if not trace:
        return "", ""
    lines = _lines(trace)
    for i, line in enumerate(lines):
        stripped = line.strip()
        if TECHNICAL_BANNER in stripped and stripped.startswith('#'):
            start = i
            while start > 0 and lines[start - 1].strip().startswith('#'):
                start -= 1
            end = i + 1
            while end < len(lines) and lines[end].strip().startswith('#'):
                end += 1
            return "\n".join(lines[:start]), "\n".join(lines[end:])
    return "", "\n".join(lines)


def verdict_text(trace: str) -> str:
    """
    The Master's Verdict in plain language, from 'Seen from ...' to the end of 'IN A NUTSHELL',
    without the reading guide, the title and the separators ('' for an engine without it).
    """
    head, _ = split_trace(trace)
    if not head:
        return ""
    lines = _lines(head)
    start = next((i + 1 for i, line in enumerate(lines) if _VERDICT_HEADER in line), None)
    if start is None:
        # No title: everything after the reading guide (its paragraph ends at a blank line)
        start = 0
        guide = next((i for i, line in enumerate(lines) if "Reading guide" in line), None)
        if guide is not None:
            start = guide + 1
            while start < len(lines) and lines[start].strip():
                start += 1
    body = []
    for line in lines[start:]:
        stripped = line.strip()
        if stripped.startswith('info ') or "Reading guide" in stripped:
            continue
        if len(stripped) >= 16 and set(stripped) == {'='}:
            continue                                      # separators of the verdict
        if not stripped and body and not body[-1].strip():
            continue                                      # one blank line between the paragraphs
        body.append(line)
    return _trim(body)


def is_in_check(trace: str) -> bool:
    """True when the side to move is in check (older engines: their one-line trace)."""
    if not trace:
        return False
    if trace.strip() == IN_CHECK_TRACE or _IN_CHECK_MARKER in trace:
        return True
    return quiescence_status(trace) is not None and bool(re.search(r'^\s*- \w+ is (?:in check|checkmated)',
                                                                   quiescence_block(trace), re.M))


def quiescence_status(trace: str):
    """
    QUIESCENT, NOT_QUIESCENT or TERMINAL from the QUIESCENCE block of the output of 'eval'
    (Alexander 10, ShashChess 43.1), or of its legacy marker; None for an older engine.
    """
    if not trace:
        return None
    stripped = trace.strip()
    if stripped in (IN_CHECK_TRACE, NOT_QUIESCENT_TRACE):
        return NOT_QUIESCENT if stripped == NOT_QUIESCENT_TRACE or _QUIESCENCE_LINE.search(trace) else None
    if stripped == TERMINAL_TRACE:
        return TERMINAL
    match = _QUIESCENCE_LINE.search(trace)
    return match.group(1) if match else None


# "- White has a tactic: e7b7 d4d3, winning 100 cp of material." / "- Black threatens, if it were its move: ..."
# / "- White has a tactic: mate in 2 (d1d8 e8f7 h5f7)." (quiescence.cpp, describe)
_PENDING_LINE = re.compile(r'^(\s*- (?:White|Black) )(has a tactic|threatens, if it were its move)(: (?:mate in \d+ \()?)'
                           r'((?:[a-h][1-8][a-h][1-8][qrbn]?)(?: [a-h][1-8][a-h][1-8][qrbn]?)*)((?:,|\)).*)$')
TACTICAL_MOMENT = "tactical_moment"
QUIET_POSITION = "quiet_position"
# The two kinds in plain words (card and evidence package of the competitive profile)
POSITION_KIND_DEFINITION = (
    "Alexander 10 says whether a position is quiescent. Tactical moment: a check, a tactic or a threat is pending "
    "(within two moves plus captures and checks), so the move is decided by calculation and an error is a tactic "
    "missed or allowed. Quiet position: nothing is pending, the move is a positional decision and an error is a wrong "
    "strategic choice, or a deeper tactic. In a tactical moment the card gives no static analysis: it shows what is "
    "pending.")


def pending_in_san(block: str, fen: str) -> str:
    """
    The QUIESCENCE block with the pending lines in SAN, numbered from the position ('White has a tactic:
    44.Rxb7 d3'), for a reader: the engine writes them in UCI. A threat is played as if the opponent had
    the move. Lines that cannot be read are left as they are.
    """
    try:
        import chess
    except ImportError:                                            # pragma: no cover
        return block
    out = []
    for line in block.split("\n"):
        m = _PENDING_LINE.match(line)
        if m:
            try:
                board = chess.Board(fen)
                if m.group(2).startswith("threatens"):
                    board.push(chess.Move.null())
                words = []
                for i, uci in enumerate(m.group(4).split()):
                    move = chess.Move.from_uci(uci)
                    if move not in board.legal_moves:
                        raise ValueError(uci)
                    number = board.fullmove_number
                    if board.turn == chess.WHITE:
                        words.append(f"{number}.{board.san(move)}")
                    else:
                        words.append(f"{number}...{board.san(move)}" if i == 0 else board.san(move))
                    board.push(move)
                line = m.group(1) + m.group(2) + m.group(3) + " ".join(words) + m.group(5)
            except (ValueError, AssertionError):
                pass
        out.append(line)
    return "\n".join(out)


def position_kind(trace: Optional[str]) -> Optional[str]:
    """
    Kind of the position of a move, from what the annotations keep of 'eval' (Alexander 10): a tactical
    moment (a check, a tactic or a threat pending: no static analysis) or a quiet position (a static
    analysis). None for a move without trace. It is meaningful only for annotations of an engine that
    says whether a position is quiescent: the caller checks that (any NOT_QUIESCENT_TRACE in the games).
    """
    if not trace:
        return None
    # the legacy markers of the annotations, or a whole output of 'eval' that is not quiescent
    return QUIET_POSITION if has_static_analysis(trace) else TACTICAL_MOMENT


def has_static_analysis(trace: str) -> bool:
    """
    False when the output (or legacy trace) says that there is no static analysis: a position
    that is not quiescent, a finished game, the side to move in check. True otherwise, also for
    an older engine.
    """
    if not trace:
        return False
    if trace.strip() in NO_STATIC_TRACES:
        return False
    status = quiescence_status(trace)
    return status is None or status == QUIESCENT


def quiescence_block(trace: str) -> str:
    """The QUIESCENCE block (status, reasons, what it means), without its separators ('' if none)."""
    if not trace:
        return ""
    lines = _lines(trace)
    start = next((i for i, line in enumerate(lines) if _QUIESCENCE_LINE.match(line.strip())), None)
    if start is None:
        return ""
    block = []
    for line in lines[start:]:
        if _SEPARATOR.match(line.strip()):
            break
        block.append(line)
    return _trim(block)


def _opens_module(line: str) -> bool:
    stripped = line.strip()
    return bool(_TERM_ROW.match(line)) or stripped.startswith(_MODULE_STARTS)


def legacy_trace(trace: str) -> str:
    """
    The trace read by the internal computations: for the new engines the technical part
    without the blocks they added (the older trace), 'Final evaluation: none (in check)' when
    the side to move is in check; for an older engine its output, unchanged.
    """
    status = quiescence_status(trace)
    if status is not None and status != QUIESCENT:
        # Alexander 10 / ShashChess 43.1: no static analysis (the output is the quiescence block)
        if trace.strip() in NO_STATIC_TRACES:
            return trace.strip()
        if status == TERMINAL:
            return TERMINAL_TRACE
        return IN_CHECK_TRACE if is_in_check(trace) else NOT_QUIESCENT_TRACE
    if not has_verdict(trace):
        return trace or ""
    _, technical = split_trace(trace)
    if _IN_CHECK_MARKER in technical:
        return IN_CHECK_TRACE
    lines = technical.split('\n')
    kept = []
    i, n = 0, len(lines)
    while i < n:
        stripped = lines[i].strip()
        # Alexander: the counterfactual analysis (plans) closes the output
        if stripped.startswith("=== COUNTERFACTUAL ANALYSIS"):
            if kept and _SEPARATOR.match(kept[-1].strip()):
                kept.pop()
            break
        # Alexander 10, ShashChess 43.1: the details of the quiescence search, its rows only (in ShashChess the
        # older trace follows it directly: the rule of the blocks below would cut it up to the end)
        if _SEPARATOR.match(stripped) and i + 1 < n and _QUIESCENCE_TITLE.match(lines[i + 1].strip()):
            j = i + 2
            while j < n and _QUIESCENCE_ROW.match(lines[j]):
                j += 1
            i = j
            continue
        # Alexander: the advanced general modules and the evaluation matrix, up to the table of the terms
        if stripped.startswith("=== ADVANCED GENERAL MODULES"):
            j = i + 1
            while j < n and not re.match(r'^\s*ELEMENT\s*\|', lines[j]):
                j += 1
            i = j
            continue
        # A separator line with a '=== ... ===' title opens a block added by the new versions:
        # it runs up to the next module of the older trace (Alexander) or to the end (ShashChess)
        if _SEPARATOR.match(stripped) and i + 1 < n and _BLOCK_TITLE.match(lines[i + 1].strip()):
            j = i + 2
            while j < n and not _opens_module(lines[j]):
                j += 1
            i = j
            continue
        # ShashChess: the strategic synthesis, up to the summary of the static analysis
        if stripped == "--- STRATEGIC SYNTHESIS ---":
            j = i + 1
            while j < n and not lines[j].strip().startswith("Final Static Activity Evaluation"):
                j += 1
            if j < n and j - 1 > i and set(lines[j - 1].strip()) == {'='}:
                j -= 1                                    # the '=====' line above the summary is older
            i = j
            continue
        kept.append(lines[i])
        i += 1
    return _trim(kept)


def display_trace(trace: str) -> Tuple[str, str]:
    """
    What the card shows for a trace: ('verdict', the Master's Verdict, with the school's view of
    a chess school) for the new engines, ('quiescence', the QUIESCENCE block) for a position
    that is not quiescent (Alexander 10, ShashChess 43.1: no static analysis), ('trace', the
    whole output) for an older engine, ('', '') for no trace.
    """
    if not trace:
        return "", ""
    status = quiescence_status(trace)
    if status is not None and status != QUIESCENT:
        return "quiescence", quiescence_block(trace) or trace.strip()
    verdict = verdict_text(trace)
    if verdict:
        return "verdict", verdict
    return "trace", trace


SCHOOL_VIEW_TITLE = ">>> THE SCHOOL'S VIEW:"            # ">>> THE SCHOOL'S VIEW: <school> <<<" (Alexander 10)


def school_view(trace: str) -> str:
    """
    The school's view in the output of 'eval' of Alexander 10 with a chess school loaded: from its title
    ('>>> THE SCHOOL'S VIEW: <school> <<<') to the end of the part before the technical parameters, without
    the separators. '' when there is none: no school (or the base ontology), a position that is not quiescent
    (no static analysis at all), an engine without the chess school.
    """
    if not trace or quiescence_status(trace) not in (None, QUIESCENT):
        return ""
    head, _ = split_trace(trace)
    lines = _lines(head)
    start = next((i for i, line in enumerate(lines) if line.strip().startswith(SCHOOL_VIEW_TITLE)), None)
    if start is None:
        return ""
    body = []
    for line in lines[start:]:
        stripped = line.strip()
        if stripped.startswith('info ') or (len(stripped) >= 16 and set(stripped) == {'='}):
            continue
        if not stripped and body and not body[-1].strip():
            continue                                      # one blank line between the blocks
        body.append(line)
    return _trim(body)
