/*
  Alexander, a UCI chess playing engine derived from Stockfish
  Copyright (C) 2004-2026 The Alexander developers (see AUTHORS file)

  Alexander is free software: you can redistribute it and/or modify
  it under the terms of the GNU General Public License as published by
  the Free Software Foundation, either version 3 of the License, or
  (at your option) any later version.

  Alexander is distributed in the hope that it will be useful,
  but WITHOUT ANY WARRANTY; without even the implied warranty of
  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
  GNU General Public License for more details.

  You should have received a copy of the GNU General Public License
  along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#include "evaluate.h"

#include <algorithm>
#include <cassert>
#include <cstdlib>
#include <iomanip>
#include <sstream>
#include "handicap/evaluate_handicap.h"
#include "position.h"
#include "types.h"
#include "uci.h"
#include "pawns.h"
#include "bitboard.h"
#include "material.h"
#include <cstring>  // For std::memset
#include <string>
#include "handicap/trace/trace.h"
#include "wdl/win_probability.h"
#include "ontology/ontology.h"  // [SC:ontology]
#include "handicap/trace/quiescence.h"  // [SC:quiescence]
namespace Alexander {

using namespace Attacks;  // Stockfish 19 moved the attack tables to Alexander::Attacks
using namespace Trace;
namespace {

// [SC:ontology] The constants below are the GENERIC part of the evaluation: they are no longer
// constexpr because a chess school (.ont file, UCI option "Chess School") may change them.
// Eval::register_parameters() (end of this file) attaches each of them to its concept of the
// ontology; the base ontology keeps exactly these values. The algorithms that use them (the
// DETAILED part) do not change.

// Threshold for lazy and space evaluation
constexpr Value LazyThreshold1 = Value(3622);
constexpr Value LazyThreshold2 = Value(1962);
Value           SpaceThreshold = Value(11551);

// KingAttackWeights[PieceType] contains king attack weights by piece type
int KingAttackWeights[PIECE_TYPE_NB] = {0, 0, 76, 46, 45, 14};

// SafeCheck[PieceType][single/multiple] contains safe check bonus by piece type,
// higher if multiple safe checks are possible for that piece type.
int SafeCheck[PIECE_TYPE_NB][2] = {{}, {}, {805, 1292}, {650, 984}, {1071, 1886}, {730, 1128}};

// [SC:ontology] Coefficients of the king danger formula of Evaluation::king()
enum {
    KD_WEAK_RING,
    KD_UNSAFE_CHECKS,
    KD_BLOCKERS,
    KD_KING_ATTACKS,
    KD_FLANK_ATTACK,
    KD_NO_QUEEN,
    KD_KNIGHT_DEFENDER,
    KD_SHELTER,
    KD_FLANK_DEFENSE,
    KD_OFFSET,
    KD_NB
};
int KingDanger[KD_NB] = {183, 148, 98, 69, 3, 873, 100, 6, 4, 37};
#define S(mg, eg) make_score(mg, eg)

// MobilityBonus[PieceType-2][attacked] contains bonuses for middle and end game,
// indexed by piece type and number of attacked squares in the mobility area.
ScoreForClassical MobilityBonus[][32] = {
  {S(-62, -79), S(-53, -57), S(-12, -31), S(-3, -17), S(3, 7), S(12, 13),  // Knight
   S(21, 16), S(28, 21), S(37, 26)},
  {S(-47, -59), S(-20, -25), S(14, -8), S(29, 12), S(39, 21), S(53, 40),  // Bishop
   S(53, 56), S(60, 58), S(62, 65), S(69, 72), S(78, 78), S(83, 87), S(91, 88), S(96, 98)},
  {S(-60, -82), S(-24, -15), S(0, 17), S(3, 43), S(4, 72), S(14, 100),  // Rook
   S(20, 102), S(30, 122), S(41, 133), S(41, 139), S(41, 153), S(45, 160), S(57, 165), S(58, 170),
   S(67, 175)},
  {S(-29, -49), S(-16, -29), S(-8, -8),   S(-8, 17),   S(18, 39),   S(25, 54),  // Queen
   S(23, 59),   S(37, 73),   S(41, 76),   S(54, 95),   S(65, 95),   S(68, 101),
   S(69, 124),  S(70, 128),  S(70, 132),  S(70, 133),  S(71, 136),  S(72, 140),
   S(74, 147),  S(76, 149),  S(90, 153),  S(104, 169), S(105, 171), S(106, 171),
   S(112, 178), S(114, 185), S(114, 187), S(119, 221)}};

// BishopPawns[distance from edge] contains a file-dependent penalty for pawns on
// squares of the same color as our bishop.
ScoreForClassical BishopPawns[int(FILE_NB) / 2] = {S(3, 8), S(3, 9), S(2, 7), S(3, 7)};

// KingProtector[knight/bishop] contains penalty for each distance unit to own king
ScoreForClassical KingProtector[] = {S(9, 9), S(7, 9)};

// Outpost[knight/bishop] contains bonuses for each knight or bishop occupying a
// pawn protected square on rank 4 to 6 which is also safe from a pawn attack.
ScoreForClassical Outpost[] = {S(54, 34), S(31, 25)};

// PassedRank[Rank] contains a bonus according to the rank of a passed pawn
ScoreForClassical PassedRank[RANK_NB] = {S(0, 0),   S(2, 38),    S(15, 36),  S(22, 50),
                                                   S(64, 81), S(166, 184), S(284, 269)};

ScoreForClassical RookOnClosedFile = S(10, 5);
ScoreForClassical RookOnOpenFile[] = {S(18, 8), S(49, 26)};

// ThreatByMinor/ByRook[attacked PieceType] contains bonuses according to
// which piece type attacks which one. Attacks on lesser pieces which are
// pawn-defended are not considered.
ScoreForClassical ThreatByMinor[PIECE_TYPE_NB] = {S(0, 0),   S(6, 37),    S(64, 50),
                                                            S(82, 57), S(103, 130), S(81, 163)};

ScoreForClassical ThreatByRook[PIECE_TYPE_NB] = {S(0, 0),   S(3, 44), S(36, 71),
                                                           S(44, 59), S(0, 39), S(60, 39)};

Value CorneredBishop = Value(50);

// Assorted bonuses and penalties
ScoreForClassical UncontestedOutpost  = S(0, 10);
ScoreForClassical BishopOnKingRing    = S(24, 0);
ScoreForClassical BishopXRayPawns     = S(4, 5);
ScoreForClassical FlankAttacks        = S(8, 0);
ScoreForClassical Hanging             = S(72, 40);
ScoreForClassical KnightOnQueen       = S(16, 11);
ScoreForClassical LongDiagonalBishop  = S(45, 0);
ScoreForClassical MinorBehindPawn     = S(18, 3);
ScoreForClassical PassedFile          = S(13, 8);
ScoreForClassical PawnlessFlank       = S(19, 97);
ScoreForClassical ReachableOutpost    = S(33, 19);
ScoreForClassical RestrictedPiece     = S(6, 7);
ScoreForClassical RookOnKingRing      = S(16, 0);
ScoreForClassical SliderOnQueen       = S(62, 21);
ScoreForClassical ThreatByKing        = S(24, 87);
ScoreForClassical ThreatByPawnPush    = S(48, 39);
ScoreForClassical ThreatBySafePawn    = S(167, 99);
ScoreForClassical TrappedRook         = S(55, 13);
ScoreForClassical WeakQueenProtection = S(14, 0);
ScoreForClassical WeakQueen           = S(57, 19);
#undef S

// Evaluation class computes and stores attacks tables and other working data
template<Trace::Tracing T>
class Evaluation {
   public:
    Evaluation() = delete;
    explicit Evaluation(const Position& p) :
        pos(p) {}
    Evaluation& operator=(const Evaluation&) = delete;
    Value       value();

   private:
    template<Color Us>
    void initialize();
    template<Color Us, PieceType Pt>
    ScoreForClassical pieces();
    template<Color Us>
    ScoreForClassical king() const;
    template<Color Us>
    ScoreForClassical threats() const;
    template<Color Us>
    ScoreForClassical passed() const;
    template<Color Us>
    ScoreForClassical space() const;
    Value             winnable(ScoreForClassical score) const;
    const Position&   pos;
    Material::Entry*  me;
    Pawns::Entry*     pe;
    Bitboard          mobilityArea[COLOR_NB];
    ScoreForClassical mobility[COLOR_NB] = {SCORE_ZERO, SCORE_ZERO};

    // attackedBy[color][piece type] is a bitboard representing all squares
    // attacked by a given color and piece type. Special "piece types" which
    // is also calculated is ALL_PIECES.
    Bitboard attackedBy[COLOR_NB][PIECE_TYPE_NB];

    // attackedBy2[color] are the squares attacked by at least 2 units of a given
    // color, including x-rays. But diagonal x-rays through pawns are not computed.
    Bitboard attackedBy2[COLOR_NB];

    // kingRing[color] are the squares adjacent to the king plus some other
    // very near squares, depending on king position.
    Bitboard kingRing[COLOR_NB];

    // kingAttackersCount[color] is the number of pieces of the given color
    // which attack a square in the kingRing of the enemy king.
    int kingAttackersCount[COLOR_NB];

    // kingAttackersWeight[color] is the sum of the "weights" of the pieces of
    // the given color which attack a square in the kingRing of the enemy king.
    // The weights of the individual piece types are given by the elements in
    // the KingAttackWeights array.
    int kingAttackersWeight[COLOR_NB];

    // kingAttacksCount[color] is the number of attacks by the given color to
    // squares directly adjacent to the enemy king. Pieces which attack more
    // than one square are counted multiple times. For instance, if there is
    // a white knight on g5 and black's king is on g8, this white knight adds 2
    // to kingAttacksCount[WHITE].
    int kingAttacksCount[COLOR_NB];
    // Helper that counts the detailed mobility by area
    template<Color Us, PieceType Pt>
    void update_mobility_area_counts(Bitboard attacks) {
        if constexpr (T)
        {
            while (attacks)
            {
                Square s    = pop_lsb(attacks);
                Area   area = Trace::area_of(s);
                Trace::mobility_area_counts[Us][area]++;
            }
        }
    }
};
// Evaluation::initialize() computes king and pawn attacks, and the king ring
// bitboard for a given color. This is done at the beginning of the evaluation.

template<Trace::Tracing T>
template<Color Us>
void Evaluation<T>::initialize() {

    constexpr Color     Them     = ~Us;
    constexpr Direction Up       = pawn_push(Us);
    constexpr Direction Down     = -Up;
    constexpr Bitboard  LowRanks = (Us == WHITE ? Rank2BB | Rank3BB : Rank7BB | Rank6BB);

    const Square ksq = pos.square<KING>(Us);

    Bitboard dblAttackByPawn = pawn_double_attacks_bb<Us>(pos.pieces(Us, PAWN));

    // Find our pawns that are blocked or on the first two ranks
    Bitboard b = pos.pieces(Us, PAWN) & (shift<Down>(pos.pieces()) | LowRanks);

    // Squares occupied by those pawns, by our king or queen, by blockers to attacks on our king
    // or controlled by enemy pawns are excluded from the mobility area.
    mobilityArea[Us] =
      ~(b | pos.pieces(Us, KING, QUEEN) | pos.blockers_for_king(Us) | pe->pawn_attacks(Them));

    // Initialize attackedBy[] for king and pawns
    attackedBy[Us][KING]       = attacks_bb<KING>(ksq);
    attackedBy[Us][PAWN]       = pe->pawn_attacks(Us);
    attackedBy[Us][ALL_PIECES] = attackedBy[Us][KING] | attackedBy[Us][PAWN];
    attackedBy2[Us]            = dblAttackByPawn | (attackedBy[Us][KING] & attackedBy[Us][PAWN]);

    // Init our king safety tables
    Square s     = make_square(std::clamp(file_of(ksq), FILE_B, FILE_G),
                               std::clamp(rank_of(ksq), RANK_2, RANK_7));
    kingRing[Us] = attacks_bb<KING>(s) | s;

    kingAttackersCount[Them] = popcount(kingRing[Us] & pe->pawn_attacks(Them));
    kingAttacksCount[Them] = kingAttackersWeight[Them] = 0;

    // Remove from kingRing[] the squares defended by two pawns
    kingRing[Us] &= ~dblAttackByPawn;
}


// Evaluation::pieces() scores pieces of a given color and type

template<Trace::Tracing T>
template<Color Us, PieceType Pt>
ScoreForClassical Evaluation<T>::pieces() {

    constexpr Color                      Them = ~Us;
    [[maybe_unused]] constexpr Direction Down = -pawn_push(Us);
    [[maybe_unused]] constexpr Bitboard  OutpostRanks =
      (Us == WHITE ? Rank4BB | Rank5BB | Rank6BB : Rank5BB | Rank4BB | Rank3BB);
    Bitboard          b1 = pos.pieces(Us, Pt);
    Bitboard          b, bb;
    ScoreForClassical score = SCORE_ZERO;

    attackedBy[Us][Pt] = 0;

    while (b1)
    {
        Square s = pop_lsb(b1);

        // Find attacked squares, including x-ray attacks for bishops and rooks
        b = Pt == BISHOP ? attacks_bb<BISHOP>(s, pos.pieces() ^ pos.pieces(QUEEN))
          : Pt == ROOK
            ? attacks_bb<ROOK>(s, pos.pieces() ^ pos.pieces(QUEEN) ^ pos.pieces(Us, ROOK))
            : attacks_bb<Pt>(s, pos.pieces());

        if (pos.blockers_for_king(Us) & s)
            b &= line_bb(pos.square<KING>(Us), s);

        attackedBy2[Us] |= attackedBy[Us][ALL_PIECES] & b;
        attackedBy[Us][Pt] |= b;
        attackedBy[Us][ALL_PIECES] |= b;

        if (b & kingRing[Them])
        {
            kingAttackersCount[Us]++;
            kingAttackersWeight[Us] += KingAttackWeights[Pt];
            kingAttacksCount[Us] += popcount(b & attackedBy[Them][KING]);
        }

        else if (Pt == ROOK && (file_bb(s) & kingRing[Them]))
            score += RookOnKingRing;

        else if (Pt == BISHOP && (attacks_bb<BISHOP>(s, pos.pieces(PAWN)) & kingRing[Them]))
            score += BishopOnKingRing;

        int mob = popcount(b & mobilityArea[Us]);
        mobility[Us] += MobilityBonus[Pt - 2][mob];

        // DETAILED MOBILITY COUNTS BY AREA (all piece types together)
        Bitboard mobility_attacks = b & mobilityArea[Us];
        update_mobility_area_counts<Us, Pt>(mobility_attacks);

        if constexpr (Pt == BISHOP || Pt == KNIGHT)
        {
            // Bonus if the piece is on an outpost square or can reach one
            // Bonus for knights (UncontestedOutpost) if few relevant targets
            bb = OutpostRanks & (attackedBy[Us][PAWN] | shift<Down>(pos.pieces(PAWN)))
               & ~pe->pawn_attacks_span(Them);
            Bitboard targets = pos.pieces(Them) & ~pos.pieces(PAWN);

            if (Pt == KNIGHT && bb & s & ~CenterFiles  // on a side outpost
                && !(b & targets)                      // no relevant attacks
                && (!more_than_one(targets & (s & QueenSide ? QueenSide : KingSide))))
                score += UncontestedOutpost
                       * popcount(pos.pieces(PAWN) & (s & QueenSide ? QueenSide : KingSide));
            else if (bb & s)
                score += Outpost[Pt == BISHOP];
            else if (Pt == KNIGHT && bb & b & ~pos.pieces(Us))
                score += ReachableOutpost;

            // Bonus for a knight or bishop shielded by pawn
            if (shift<Down>(pos.pieces(PAWN)) & s)
                score += MinorBehindPawn;

            // Penalty if the piece is far from the king
            score -= KingProtector[Pt == BISHOP] * distance(pos.square<KING>(Us), s);

            if constexpr (Pt == BISHOP)
            {
                // Penalty according to the number of our pawns on the same color square as the
                // bishop, bigger when the center files are blocked with pawns and smaller
                // when the bishop is outside the pawn chain.
                Bitboard blocked = pos.pieces(Us, PAWN) & shift<Down>(pos.pieces());

                score -= BishopPawns[edge_distance(file_of(s))]
                       * pos.pawns_on_same_color_squares(Us, s)
                       * (!(attackedBy[Us][PAWN] & s) + popcount(blocked & CenterFiles));

                // Penalty for all enemy pawns x-rayed
                score -= BishopXRayPawns * popcount(attacks_bb<BISHOP>(s) & pos.pieces(Them, PAWN));

                // Bonus for bishop on a long diagonal which can "see" both center squares
                if (more_than_one(attacks_bb<BISHOP>(s, pos.pieces(PAWN)) & Center))
                    score += LongDiagonalBishop;

                // An important Chess960 pattern: a cornered bishop blocked by a friendly
                // pawn diagonally in front of it is a very serious problem, especially
                // when that pawn is also blocked.
                if (pos.is_chess960()
                    && (s == relative_square(Us, SQ_A1) || s == relative_square(Us, SQ_H1)))
                {
                    Direction d = pawn_push(Us) + (file_of(s) == FILE_A ? EAST : WEST);
                    if (pos.piece_on(s + d) == make_piece(Us, PAWN))
                        score -= !pos.empty(s + d + pawn_push(Us))
                                 ? 4 * make_score(CorneredBishop, CorneredBishop)
                                 : 3 * make_score(CorneredBishop, CorneredBishop);
                }
            }
        }

        if constexpr (Pt == ROOK)
        {
            // Bonuses for rook on a (semi-)open or closed file
            if (pos.is_on_semiopen_file(Us, s))
            {
                score += RookOnOpenFile[pos.is_on_semiopen_file(Them, s)];
            }
            else
            {
                // If our pawn on this file is blocked, increase penalty
                if (pos.pieces(Us, PAWN) & shift<Down>(pos.pieces()) & file_bb(s))
                {
                    score -= RookOnClosedFile;
                }

                // Penalty when trapped by the king, even more if the king cannot castle
                if (mob <= 3)
                {
                    File kf = file_of(pos.square<KING>(Us));
                    if ((kf < FILE_E) == (file_of(s) < kf))
                        score -= TrappedRook * (1 + !pos.castling_rights(Us));
                }
            }
        }

        if constexpr (Pt == QUEEN)
        {
            // Penalty if any relative pin or discovered attack against the queen
            Bitboard queenPinners;

            if (pos.slider_blockers(pos.pieces(Them, ROOK, BISHOP), s, queenPinners))
                score -= WeakQueen;
        }
    }
    if constexpr (T)
        Trace::add(Pt, Us, score);

    return score;
}

// Evaluation::king() assigns bonuses and penalties to a king of a given color

template<Trace::Tracing T>
template<Color Us>
ScoreForClassical Evaluation<T>::king() const {

    constexpr Color    Them = ~Us;
    constexpr Bitboard Camp = (Us == WHITE ? AllSquaresBB ^ Rank6BB ^ Rank7BB ^ Rank8BB
                                           : AllSquaresBB ^ Rank1BB ^ Rank2BB ^ Rank3BB);

    Bitboard     weak, b1, b2, b3, safe, unsafeChecks = 0;
    Bitboard     rookChecks, queenChecks, bishopChecks, knightChecks;
    int          kingDanger = 0;
    const Square ksq        = pos.square<KING>(Us);

    // Init the score with king shelter and enemy pawns storm
    ScoreForClassical score = pe->king_safety<Us>(pos);

    // Attacked squares defended at most once by our queen or king
    weak = attackedBy[Them][ALL_PIECES] & ~attackedBy2[Us]
         & (~attackedBy[Us][ALL_PIECES] | attackedBy[Us][KING] | attackedBy[Us][QUEEN]);

    // Analyse the safe enemy's checks which are possible on next move
    safe = ~pos.pieces(Them);
    safe &= ~attackedBy[Us][ALL_PIECES] | (weak & attackedBy2[Them]);

    b1 = attacks_bb<ROOK>(ksq, pos.pieces() ^ pos.pieces(Us, QUEEN));
    b2 = attacks_bb<BISHOP>(ksq, pos.pieces() ^ pos.pieces(Us, QUEEN));

    // Enemy rooks checks
    rookChecks = b1 & attackedBy[Them][ROOK] & safe;
    if (rookChecks)
        kingDanger += SafeCheck[ROOK][more_than_one(rookChecks)];
    else
        unsafeChecks |= b1 & attackedBy[Them][ROOK];

    // Enemy queen safe checks: count them only if the checks are from squares from
    // which opponent cannot give a rook check, because rook checks are more valuable.
    queenChecks =
      (b1 | b2) & attackedBy[Them][QUEEN] & safe & ~(attackedBy[Us][QUEEN] | rookChecks);
    if (queenChecks)
        kingDanger += SafeCheck[QUEEN][more_than_one(queenChecks)];

    // Enemy bishops checks: count them only if they are from squares from which
    // opponent cannot give a queen check, because queen checks are more valuable.
    bishopChecks = b2 & attackedBy[Them][BISHOP] & safe & ~queenChecks;
    if (bishopChecks)
        kingDanger += SafeCheck[BISHOP][more_than_one(bishopChecks)];

    else
        unsafeChecks |= b2 & attackedBy[Them][BISHOP];

    // Enemy knights checks
    knightChecks = attacks_bb<KNIGHT>(ksq) & attackedBy[Them][KNIGHT];
    if (knightChecks & safe)
        kingDanger += SafeCheck[KNIGHT][more_than_one(knightChecks & safe)];
    else
        unsafeChecks |= knightChecks;

    // Find the squares that opponent attacks in our king flank, the squares
    // which they attack twice in that flank, and the squares that we defend.
    b1 = attackedBy[Them][ALL_PIECES] & KingFlank[file_of(ksq)] & Camp;
    b2 = b1 & attackedBy2[Them];
    b3 = attackedBy[Us][ALL_PIECES] & KingFlank[file_of(ksq)] & Camp;

    int kingFlankAttack  = popcount(b1) + popcount(b2);
    int kingFlankDefense = popcount(b3);

    // [SC:ontology] coefficients from KingDanger[] (base values in the comments)
    kingDanger += kingAttackersCount[Them] * kingAttackersWeight[Them]  // (~10 Elo)
                + KingDanger[KD_WEAK_RING] * popcount(kingRing[Us] & weak)              // 183
                + KingDanger[KD_UNSAFE_CHECKS] * popcount(unsafeChecks)                 // 148
                + KingDanger[KD_BLOCKERS] * popcount(pos.blockers_for_king(Us))         // 98
                + KingDanger[KD_KING_ATTACKS] * kingAttacksCount[Them]                  // 69
                + KingDanger[KD_FLANK_ATTACK] * kingFlankAttack * kingFlankAttack / 8   // 3
                + mg_value(mobility[Them] - mobility[Us])                              // (~0.5 Elo)
                - KingDanger[KD_NO_QUEEN] * !pos.count<QUEEN>(Them)                     // 873
                - KingDanger[KD_KNIGHT_DEFENDER]
                    * bool(attackedBy[Us][KNIGHT] & attackedBy[Us][KING])               // 100
                - KingDanger[KD_SHELTER] * mg_value(score) / 8                          // 6
                - KingDanger[KD_FLANK_DEFENSE] * kingFlankDefense                       // 4
                + KingDanger[KD_OFFSET];                                                // 37

    // Transform the kingDanger units into a Score, and subtract it from the evaluation
    if (kingDanger > 100)
        score -= make_score(kingDanger * kingDanger / 4096, kingDanger / 16);

    // Penalty when our king is on a pawnless flank
    if (!(pos.pieces(PAWN) & KingFlank[file_of(ksq)]))
        score -= PawnlessFlank;

    // Penalty if king flank is under attack, potentially moving toward the king
    score -= FlankAttacks * kingFlankAttack;

    if constexpr (T)
        Trace::add(KING, Us, score);

    return score;
}


// Evaluation::threats() assigns bonuses according to the types of the
// attacking and the attacked pieces.

template<Trace::Tracing T>
template<Color Us>
ScoreForClassical Evaluation<T>::threats() const {

    constexpr Color     Them     = ~Us;
    constexpr Direction Up       = pawn_push(Us);
    constexpr Bitboard  TRank3BB = (Us == WHITE ? Rank3BB : Rank6BB);

    Bitboard          b, weak, defended, nonPawnEnemies, stronglyProtected, safe;
    ScoreForClassical score = SCORE_ZERO;

    // Non-pawn enemies
    nonPawnEnemies = pos.pieces(Them) & ~pos.pieces(PAWN);

    // Squares strongly protected by the enemy, either because they defend the
    // square with a pawn, or because they defend the square twice and we don't.
    stronglyProtected = attackedBy[Them][PAWN] | (attackedBy2[Them] & ~attackedBy2[Us]);

    // Non-pawn enemies, strongly protected
    defended = nonPawnEnemies & stronglyProtected;

    // Enemies not strongly protected and under our attack
    weak = pos.pieces(Them) & ~stronglyProtected & attackedBy[Us][ALL_PIECES];

    // Bonus according to the kind of attacking pieces
    if (defended | weak)
    {
        b = (defended | weak) & (attackedBy[Us][KNIGHT] | attackedBy[Us][BISHOP]);
        while (b)
            score += ThreatByMinor[type_of(pos.piece_on(pop_lsb(b)))];

        b = weak & attackedBy[Us][ROOK];
        while (b)
            score += ThreatByRook[type_of(pos.piece_on(pop_lsb(b)))];

        if (weak & attackedBy[Us][KING])
            score += ThreatByKing;

        b = ~attackedBy[Them][ALL_PIECES] | (nonPawnEnemies & attackedBy2[Us]);
        score += Hanging * popcount(weak & b);

        // Additional bonus if weak piece is only protected by a queen
        score += WeakQueenProtection * popcount(weak & attackedBy[Them][QUEEN]);
    }

    // Bonus for restricting their piece moves
    b = attackedBy[Them][ALL_PIECES] & ~stronglyProtected & attackedBy[Us][ALL_PIECES];
    score += RestrictedPiece * popcount(b);

    // Protected or unattacked squares
    safe = ~attackedBy[Them][ALL_PIECES] | attackedBy[Us][ALL_PIECES];

    // Bonus for attacking enemy pieces with our relatively safe pawns
    b = pos.pieces(Us, PAWN) & safe;
    b = pawn_attacks_bb<Us>(b) & nonPawnEnemies;
    score += ThreatBySafePawn * popcount(b);

    // Find squares where our pawns can push on the next move
    b = shift<Up>(pos.pieces(Us, PAWN)) & ~pos.pieces();
    b |= shift<Up>(b & TRank3BB) & ~pos.pieces();

    // Keep only the squares which are relatively safe
    b &= ~attackedBy[Them][PAWN] & safe;

    // Bonus for safe pawn threats on the next move
    b = pawn_attacks_bb<Us>(b) & nonPawnEnemies;
    score += ThreatByPawnPush * popcount(b);

    // Bonus for threats on the next moves against enemy queen
    if (pos.count<QUEEN>(Them) == 1)
    {
        bool queenImbalance = pos.count<QUEEN>() == 1;

        Square s = pos.square<QUEEN>(Them);
        safe     = mobilityArea[Us] & ~pos.pieces(Us, PAWN) & ~stronglyProtected;

        b = attackedBy[Us][KNIGHT] & attacks_bb<KNIGHT>(s);

        score += KnightOnQueen * popcount(b & safe) * (1 + queenImbalance);

        b = (attackedBy[Us][BISHOP] & attacks_bb<BISHOP>(s, pos.pieces()))
          | (attackedBy[Us][ROOK] & attacks_bb<ROOK>(s, pos.pieces()));

        score += SliderOnQueen * popcount(b & safe & attackedBy2[Us]) * (1 + queenImbalance);
    }

    if constexpr (T)
        Trace::add(THREAT, Us, score);

    return score;
}

// Evaluation::passed() evaluates the passed pawns and candidate passed
// pawns of the given color.

template<Trace::Tracing T>
template<Color Us>
ScoreForClassical Evaluation<T>::passed() const {

    constexpr Color     Them = ~Us;
    constexpr Direction Up   = pawn_push(Us);
    constexpr Direction Down = -Up;

    auto king_proximity = [&](Color c, Square s) {
        return std::min(distance(pos.square<KING>(c), s), 5);
    };

    Bitboard          b, bb, squaresToQueen, unsafeSquares, blockedPassers, helpers;
    ScoreForClassical score = SCORE_ZERO;

    b = pe->passed_pawns(Us);

    blockedPassers = b & shift<Down>(pos.pieces(Them, PAWN));
    if (blockedPassers)
    {
        helpers = shift<Up>(pos.pieces(Us, PAWN)) & ~pos.pieces(Them)
                & (~attackedBy2[Them] | attackedBy[Us][ALL_PIECES]);

        // Remove blocked candidate passers that don't have help to pass
        b &= ~blockedPassers | shift<WEST>(helpers) | shift<EAST>(helpers);
    }

    while (b)
    {
        Square s = pop_lsb(b);

        assert(!(pos.pieces(Them, PAWN) & forward_file_bb(Us, s + Up)));

        int r = relative_rank(Us, s);

        ScoreForClassical bonus = PassedRank[r];

        if (r > RANK_3)
        {
            int    w       = 5 * r - 13;
            Square blockSq = s + Up;

            // Adjust bonus based on the king's proximity
            bonus += make_score(
              0, (king_proximity(Them, blockSq) * 19 / 4 - king_proximity(Us, blockSq) * 2) * w);

            // If blockSq is not the queening square then consider also a second push
            if (r != RANK_7)
                bonus -= make_score(0, king_proximity(Us, blockSq + Up) * w);

            // If the pawn is free to advance, then increase the bonus
            if (pos.empty(blockSq))
            {
                squaresToQueen = forward_file_bb(Us, s);
                unsafeSquares  = passed_pawn_span(Us, s);

                bb = forward_file_bb(Them, s) & pos.pieces(ROOK, QUEEN);

                if (!(pos.pieces(Them) & bb))
                    unsafeSquares &= attackedBy[Them][ALL_PIECES] | pos.pieces(Them);

                // If there are no enemy pieces or attacks on passed pawn span, assign a big bonus.
                // Or if there is some, but they are all attacked by our pawns, assign a bit smaller bonus.
                // Otherwise assign a smaller bonus if the path to queen is not attacked
                // and even smaller bonus if it is attacked but block square is not.
                int k = !unsafeSquares                           ? 36
                      : !(unsafeSquares & ~attackedBy[Us][PAWN]) ? 30
                      : !(unsafeSquares & squaresToQueen)        ? 17
                      : !(unsafeSquares & blockSq)               ? 7
                                                                 : 0;

                // Assign a larger bonus if the block square is defended
                if ((pos.pieces(Us) & bb) || (attackedBy[Us][ALL_PIECES] & blockSq))
                    k += 5;

                bonus += make_score(k * w, k * w);
            }
        }  // r > RANK_3

        score += bonus - PassedFile * edge_distance(file_of(s));
    }

    if constexpr (T)
        Trace::add(PASSED, Us, score);

    return score;
}


// Evaluation::space() computes a space evaluation for a given side, aiming to improve game
// play in the opening. It is based on the number of safe squares on the four central files
// on ranks 2 to 4. Completely safe squares behind a friendly pawn are counted twice.
// Finally, the space bonus is multiplied by a weight which decreases according to occupancy.

template<Trace::Tracing T>
template<Color Us>
ScoreForClassical Evaluation<T>::space() const {

    // Early exit if, for example, both queens or 6 minor pieces have been exchanged
    if (pos.non_pawn_material() < SpaceThreshold)
        return SCORE_ZERO;

    constexpr Color     Them      = ~Us;
    constexpr Direction Down      = -pawn_push(Us);
    constexpr Bitboard  SpaceMask = Us == WHITE ? CenterFiles & (Rank2BB | Rank3BB | Rank4BB)
                                                : CenterFiles & (Rank7BB | Rank6BB | Rank5BB);

    // Find the available squares for our pieces inside the area defined by SpaceMask
    Bitboard safe = SpaceMask & ~pos.pieces(Us, PAWN) & ~attackedBy[Them][PAWN];

    // Find all squares which are at most three squares behind some friendly pawn
    Bitboard behind = pos.pieces(Us, PAWN);
    behind |= shift<Down>(behind);
    behind |= shift<Down + Down>(behind);

    // Compute space score based on the number of safe squares and number of our pieces
    // increased with number of total blocked pawns in position.
    int bonus  = popcount(safe) + popcount(behind & safe & ~attackedBy[Them][ALL_PIECES]);
    int weight = pos.count<ALL_PIECES>(Us) - 3 + std::min(pe->blocked_count(), 9);
    ScoreForClassical score = make_score(bonus * weight * weight / 16, 0);

    if constexpr (T)
        Trace::add(SPACE, Us, score);

    return score;
}


// Evaluation::winnable() adjusts the midgame and endgame score components, based on
// the known attacking/defending status of the players. The final value is derived
// by interpolation from the midgame and endgame values.

template<Trace::Tracing T>
Value Evaluation<T>::winnable(ScoreForClassical score) const {

    int outflanking = distance<File>(pos.square<KING>(WHITE), pos.square<KING>(BLACK))
                    + int(rank_of(pos.square<KING>(WHITE)) - rank_of(pos.square<KING>(BLACK)));

    bool pawnsOnBothFlanks = (pos.pieces(PAWN) & QueenSide) && (pos.pieces(PAWN) & KingSide);

    bool almostUnwinnable = outflanking < 0 && !pawnsOnBothFlanks;

    bool infiltration =
      rank_of(pos.square<KING>(WHITE)) > RANK_4 || rank_of(pos.square<KING>(BLACK)) < RANK_5;

    // Compute the initiative bonus for the attacking side
    int complexity = 9 * pe->passed_count() + 12 * pos.count<PAWN>() + 9 * outflanking
                   + 21 * pawnsOnBothFlanks + 24 * infiltration + 51 * !pos.non_pawn_material()
                   - 43 * almostUnwinnable - 110;

    Value mg = mg_value(score);
    Value eg = eg_value(score);

    // Now apply the bonus: note that we find the attacking side by extracting the
    // sign of the midgame or endgame values, and that we carefully cap the bonus
    // so that the midgame and endgame scores do not change sign after the bonus.
    int u = ((mg > 0) - (mg < 0)) * std::clamp(complexity + 50, -abs(mg), 0);
    int v = ((eg > 0) - (eg < 0)) * std::max(complexity, -abs(eg));

    //Handicap Mode begin
    if (Alexander::Eval::handicapConfig.winnableToEvaluate)
    {
        mg += u;
        eg += v;
    }

    //Handicap Mode end
    // Compute the scale factor for the winning side
    Color strongSide = eg > VALUE_DRAW ? WHITE : BLACK;
    int   sf         = me->scale_factor(pos, strongSide);

    // If scale factor is not already specific, scale up/down via general heuristics
    if (sf == SCALE_FACTOR_NORMAL)
    {
        if (pos.opposite_bishops())
        {
            // For pure opposite colored bishops endgames use scale factor
            // based on the number of passed pawns of the strong side.
            if (pos.non_pawn_material(WHITE) == BishopValueMg
                && pos.non_pawn_material(BLACK) == BishopValueMg)
                sf = 18 + 4 * popcount(pe->passed_pawns(strongSide));
            // For every other opposite colored bishops endgames use scale factor
            // based on the number of all pieces of the strong side.
            else
                sf = 22 + 3 * pos.count<ALL_PIECES>(strongSide);
        }
        // For rook endgames with strong side not having overwhelming pawn number advantage
        // and its pawns being on one flank and weak side protecting its pieces with a king
        // use lower scale factor.
        else if (pos.non_pawn_material(WHITE) == RookValueMg
                 && pos.non_pawn_material(BLACK) == RookValueMg
                 && pos.count<PAWN>(strongSide) - pos.count<PAWN>(~strongSide) <= 1
                 && bool(KingSide & pos.pieces(strongSide, PAWN))
                      != bool(QueenSide & pos.pieces(strongSide, PAWN))
                 && (attacks_bb<KING>(pos.square<KING>(~strongSide))
                     & pos.pieces(~strongSide, PAWN)))
            sf = 36;
        // For queen vs no queen endgames use scale factor
        // based on number of minors of side that doesn't have queen.
        else if (pos.count<QUEEN>() == 1)
            sf = 37
               + 3
                   * (pos.count<QUEEN>(WHITE) == 1
                        ? pos.count<BISHOP>(BLACK) + pos.count<KNIGHT>(BLACK)
                        : pos.count<BISHOP>(WHITE) + pos.count<KNIGHT>(WHITE));
        // In every other case use scale factor based on
        // the number of pawns of the strong side reduced if pawns are on a single flank.
        else
            sf = std::min(sf, 36 + 7 * pos.count<PAWN>(strongSide)) - 4 * !pawnsOnBothFlanks;

        // Reduce scale factor in case of pawns being on a single flank
        sf -= 4 * !pawnsOnBothFlanks;
    }

    ScoreForClassical w = make_score(mg, eg);
    w                   = apply_weights(w, WINNABLE_INDEX);  //handicap mode

    mg = mg_value(w);
    eg = eg_value(w);

    // Interpolate between the middlegame and (scaled by 'sf') endgame score
    v = mg * int(me->game_phase())
      + eg * int(PHASE_MIDGAME - me->game_phase()) * ScaleFactor(sf) / SCALE_FACTOR_NORMAL;
    v /= PHASE_MIDGAME;

    if constexpr (T)
    {
        Trace::add(WINNABLE, w);
        Trace::add(TOTAL,
                   make_score(mg * int(me->game_phase()), eg * int(PHASE_MIDGAME - me->game_phase())
                                                            * ScaleFactor(sf) / SCALE_FACTOR_NORMAL)
                     / PHASE_MIDGAME);
    }

    return Value(v);
}


// Evaluation::value() is the main function of the class. It computes the various
// parts of the evaluation and returns the value of the position from the point
// of view of the side to move.

// [SC:trace] Set only by evaluate_position_any() (debug builds check it in the assertion below)
[[maybe_unused]] static bool AllowEvalInCheck = false;

template<Tracing T>
Value Evaluation<T>::value() {

    // [SC:trace] The traced evaluation is also run on the root position when it is in check
    // (the trace then marks the static values as indicative only), and the static probes of the
    // trace evaluate positions in check through evaluate_position_any()
    assert(T == TRACE || AllowEvalInCheck || !pos.checkers());

    // Probe the material hash table
    me = Material::probe(pos);

    // If we have a specialized evaluation function for the current material
    // configuration, call it and return.
    if (me->specialized_eval_exists())
        return me->evaluate(pos);

    // Initialize score by reading the incrementally updated scores included in
    // the position object (material + piece square tables) and the material
    // imbalance. ScoreForClassical is computed internally from the white point of view.
    //from handicap mode begin
    ScoreForClassical score = apply_weights(pos.psq_score(), MATERIAL_INDEX)
                            + (Alexander::Eval::handicapConfig.imbalancesToEvaluate
                                 ? apply_weights(me->imbalance(), IMBALANCE_INDEX)
                                 : 0);  //handicap mode
    // Probe the pawn hash table
    pe = Pawns::probe(pos);
    if (Alexander::Eval::handicapConfig.pawnsToEvaluate)
    {
        score += apply_weights(pe->pawn_score(WHITE) - pe->pawn_score(BLACK), PAWN_STRUCTURE_INDEX);
        if constexpr (T)
        {
            Trace::add(PAWN, pe->pawn_score(WHITE), pe->pawn_score(BLACK));
        }
    }

    // Early exit if score is high
    auto lazy_skip = [&](Value lazyThreshold) {
        return abs(mg_value(score) + eg_value(score))
             > lazyThreshold + std::abs(pos.this_thread()->bestValue) * 5 / 4
                 + pos.non_pawn_material() / 32;
    };

    // [SC:trace] never take the lazy exits while tracing: they would leave all the dynamic
    // terms (mobility, king safety, threats, ...) at zero in unbalanced positions.
    if (!T && lazy_skip(LazyThreshold1))
        goto make_v;

    // Main evaluation begins here
    initialize<WHITE>();
    initialize<BLACK>();

    //from handicap mode begin
    // Pieces evaluated first (also populates attackedBy, attackedBy2).
    // Note that the order of evaluation of the terms is left unspecified.
    {
        ScoreForClassical knights = pieces<WHITE, KNIGHT>() - pieces<BLACK, KNIGHT>();
        ScoreForClassical bishops = pieces<WHITE, BISHOP>() - pieces<BLACK, BISHOP>();
        ScoreForClassical rooks   = pieces<WHITE, ROOK>() - pieces<BLACK, ROOK>();
        ScoreForClassical queens  = pieces<WHITE, QUEEN>() - pieces<BLACK, QUEEN>();

        score += apply_weights(knights, KNIGHT_INDEX) + apply_weights(bishops, BISHOP_INDEX)
               + apply_weights(rooks, ROOK_INDEX) + apply_weights(queens, QUEEN_INDEX);

        // [SC:trace] pieces<Us, Pt>() already stores the per-color score in the trace table:
        // overwriting it with the net value (White = net, Black = 0) made every White/Black
        // column of the trace wrong.
    }
    {
        ScoreForClassical mobilityScore = mobility[WHITE] - mobility[BLACK];
        score += apply_weights(mobilityScore, MOBILITY_INDEX);

        if constexpr (T)
        {
            Trace::add(MOBILITY, mobility[WHITE], mobility[BLACK]);  // [SC:trace] per color
        }
    }
    //from handicap mode end
    {
        ScoreForClassical kingSafetyScore = king<WHITE>() - king<BLACK>();
        score += apply_weights(kingSafetyScore, KING_SAFETY_INDEX);
        // [SC:trace] the per-color score is already traced by the term function itself
    }
    //from handicap mode begin
    if (Alexander::Eval::handicapConfig.pawnsToEvaluate)
    {
        ScoreForClassical passedScore = passed<WHITE>() - passed<BLACK>();
        score += apply_weights(passedScore, PASSED_PAWN_INDEX);
        // [SC:trace] the per-color score is already traced by the term function itself
    }

    //from handicap mode end
    if (!T && lazy_skip(LazyThreshold2))
        goto make_v;

    {
        ScoreForClassical threatsScore = threats<WHITE>() - threats<BLACK>();
        score += apply_weights(threatsScore, THREATS_INDEX);
        // [SC:trace] the per-color score is already traced by the term function itself
    }
    {
        ScoreForClassical spaceScore = space<WHITE>() - space<BLACK>();
        score += apply_weights(spaceScore, SPACE_INDEX);
        // [SC:trace] the per-color score is already traced by the term function itself
    }
    // [SC:ontology] Principles of the active chess school (none with the base ontology). The
    // school speaks only in the trace (its view of the position): its values never enter the
    // evaluation, neither in the search nor in the trace, because the engine plays according
    // to the avatar.
    if constexpr (T)
        if (Ontology::has_principles())
        {
            const Ontology::EvalContext ctx{pos,      pe,          me,      attackedBy,
                                            attackedBy2, kingRing, mobilityArea};
            ScoreForClassical           school[COLOR_NB];
            Ontology::evaluate_principles(ctx, school, true);
        }
make_v:
    // Derive single value from mg and eg parts of score
    Value v = apply_weight<EG>(winnable(score), WINNABLE_INDEX);

    // In case of tracing add all remaining individual evaluation terms
    if constexpr (T)
    {
        Trace::add(MATERIAL, pos.psq_score());
        Trace::add(IMBALANCE, me->imbalance());
    }

    // Evaluation grain
    v = (v / 16) * 16;

    // Side to move point of view
    v = (pos.side_to_move() == WHITE ? v : -v);

    return v;
}
}
namespace Eval {
Value evaluate_position(const Position& pos) {
    assert(!pos.checkers());
    return Evaluation<NO_TRACE>(pos).value();
}
// [SC:trace] As evaluate_position(), but also accepted when the side to move is in check:
// used only by the static quiescence probes of the trace, at their depth limit.
Value evaluate_position_any(const Position& pos) {
    AllowEvalInCheck = true;
    const Value v    = Evaluation<NO_TRACE>(pos).value();
    AllowEvalInCheck = false;
    return v;
}
Value evaluate(const Position& pos) {

    assert(!pos.checkers());

    // Evaluate the position without trace
    Value v = Evaluation<NO_TRACE>(pos).value();

    // Damp down the evaluation linearly when shuffling (rule50 count)
    int shuffling = pos.rule50_count();
    v             = v * (200 - shuffling) / 214;

    // If the engine is in handicap mode
    if (handicapConfig.limitStrength && handicapConfig.simulateHumanBlunders)
    {
        v = get_perturbated_value(pos, v);
    }

    // Guarantee evaluation does not hit the tablebase range
    v = std::clamp(v, VALUE_TB_LOSS_IN_MAX_PLY + 1, VALUE_TB_WIN_IN_MAX_PLY - 1);

    return v;  // Returns final evaluation
}
}  // namespace Eval

// Like evaluate(), but instead of returning a value, it returns
// a string (suitable for outputting to stdout) that contains the detailed
// descriptions and values of each evaluation term. Useful for debugging.
// Trace scores are from white's point of view
std::string Eval::trace(Position& pos) {
    // [SC:quiescence] Static analysis has a meaning only in a quiescent position: no check, no
    // tactic of the side to move, no threat of the opponent. Otherwise the trace says why and
    // stops there (handicap/trace/quiescence.h).
    const QuiescenceReport quiescence = analyze_quiescence(pos);
    if (quiescence.status != QuiescenceReport::Quiescent)
        return quiescence_summary(quiescence, pos) + quiescence_details(quiescence, pos);

    // Initialize the trace tables
    std::memset(Trace::scores, 0, sizeof(Trace::scores));
    std::memset(Trace::mobility_area_counts, 0, sizeof(Trace::mobility_area_counts));
    Ontology::traceLog.clear();  // [SC:ontology]

    pos.this_thread()->bestValue = VALUE_ZERO;
    // Create evaluation object and compute value
    Evaluation<Trace::TRACE> eval(pos);
    Value                    v = eval.value();

    // Value from White's point of view
    Value       v_white     = (pos.side_to_move() == WHITE) ? v : -v;
    uint8_t     winProb     = WDLModel::get_win_probability(v_white, pos);
    std::string shashinZone = get_shashin_zone(winProb, WHITE);
    std::string gamePhase   = get_game_phase(pos);

    // Game phase for the interpolation
    Material::Entry* materialEntry = Material::probe(pos);
    int              phase         = materialEntry->game_phase();

    // The handicap analysis function produces the trace output
    return Eval::trace_analysis(pos, v_white, winProb, shashinZone, gamePhase, phase, quiescence);
}

// [SC:trace] begin
// Runs a traced evaluation of 'pos' and returns a copy of the term table, restoring the
// global trace tables afterwards: the counterfactual modules of the trace (candidate moves,
// trades, pawn breaks) compare the term tables of several positions without disturbing the
// table of the root position, which the other modules are still reading.
Eval::TermSnapshot Eval::snapshot_terms(const Position& pos) {
    ScoreForClassical savedScores[Trace::TERM_NB][COLOR_NB];
    int               savedAreas[COLOR_NB][Trace::AREA_NB];
    std::memcpy(savedScores, Trace::scores, sizeof(savedScores));
    std::memcpy(savedAreas, Trace::mobility_area_counts, sizeof(savedAreas));
    Ontology::TraceLog savedLog;  // [SC:ontology] principles of the root position
    std::swap(savedLog, Ontology::traceLog);

    std::memset(Trace::scores, 0, sizeof(Trace::scores));
    std::memset(Trace::mobility_area_counts, 0, sizeof(Trace::mobility_area_counts));

    TermSnapshot snap;
    snap.v = Evaluation<Trace::TRACE>(pos).value();
    std::memcpy(snap.s, Trace::scores, sizeof(snap.s));

    std::memcpy(Trace::scores, savedScores, sizeof(savedScores));
    std::memcpy(Trace::mobility_area_counts, savedAreas, sizeof(savedAreas));
    std::swap(Ontology::traceLog, savedLog);
    return snap;
}
// [SC:trace] end

// [SC:ontology] Attaches the constants of the generic part of the evaluation to the concepts of
// the base ontology. Names and labels are the words of the .ont files ("param Outpost[knight]").
void Eval::register_parameters() {
    using Ontology::ParamKind;
    using L = std::vector<std::string>;
    auto score = [](const char* name, const char* concept_, ScoreForClassical* d, int n, L labels,
                    const char* doc) {
        Ontology::Parameter p;
        p.name      = name;
        p.conceptId = concept_;
        p.kind      = ParamKind::Score;
        p.data      = d;
        p.size      = n;
        p.labels    = std::move(labels);
        p.doc       = doc;
        Ontology::add_parameter(std::move(p));
    };
    auto integer = [](const char* name, const char* concept_, int* d, int n, L labels,
                      const char* doc) {
        Ontology::Parameter p;
        p.name      = name;
        p.conceptId = concept_;
        p.kind      = ParamKind::Int;
        p.data      = d;
        p.size      = n;
        p.labels    = std::move(labels);
        p.doc       = doc;
        Ontology::add_parameter(std::move(p));
    };
    const L pieces = {"none", "pawn", "knight", "bishop", "rook", "queen"};
    const L minors = {"knight", "bishop"};
    auto    counts = [](int n) {
        L l;
        for (int i = 0; i < n; ++i)
            l.push_back(std::to_string(i));
        return l;
    };

    // Pawn structure > Passed pawns
    score("PassedRank", "PassedPawns", PassedRank, RANK_NB,
          {"rank1", "rank2", "rank3", "rank4", "rank5", "rank6", "rank7", "rank8"},
          "bonus of a passed pawn by relative rank");
    score("PassedFile", "PassedPawns", &PassedFile, 1, {},
          "penalty per file of distance from the edge");
    // Minor pieces
    score("Outpost", "MinorPieces", Outpost, 2, minors, "piece on a protected outpost (ranks 4-6)");
    score("KingProtector", "MinorPieces", KingProtector, 2, minors,
          "penalty per unit of distance from the own king");
    score("MinorBehindPawn", "MinorPieces", &MinorBehindPawn, 1, {},
          "knight or bishop shielded by a pawn");
    score("ReachableOutpost", "Knights", &ReachableOutpost, 1, {},
          "knight that can reach an outpost");
    score("UncontestedOutpost", "Knights", &UncontestedOutpost, 1, {},
          "side outpost without targets: bonus per pawn of that flank");
    score("BishopPawns", "Bishops", BishopPawns, 4, {"a_h", "b_g", "c_f", "d_e"},
          "penalty per own pawn on the bishop's colour, by file of the bishop");
    score("BishopXRayPawns", "Bishops", &BishopXRayPawns, 1, {}, "penalty per enemy pawn x-rayed");
    score("LongDiagonalBishop", "Bishops", &LongDiagonalBishop, 1, {},
          "bishop seeing both center squares of a long diagonal");
    score("BishopOnKingRing", "Bishops", &BishopOnKingRing, 1, {},
          "bishop aiming at the enemy king ring through pawns");
    integer("CorneredBishop", "Bishops", &CorneredBishop, 1, {},
            "Chess960 bishop cornered by an own pawn (x3 / x4)");
    // Major pieces
    score("RookOnOpenFile", "Rooks", RookOnOpenFile, 2, {"semiopen", "open"},
          "rook on a file without own pawns (semi-open / open)");
    score("RookOnClosedFile", "Rooks", &RookOnClosedFile, 1, {},
          "penalty for a rook behind a blocked own pawn");
    score("TrappedRook", "Rooks", &TrappedRook, 1, {}, "rook trapped by its own king (x2 uncastled)");
    score("RookOnKingRing", "Rooks", &RookOnKingRing, 1, {}, "rook on a file of the enemy king ring");
    score("WeakQueen", "Queens", &WeakQueen, 1, {}, "queen exposed to a pin or a discovered attack");
    // Mobility
    score("MobilityBonus.Knight", "Mobility", MobilityBonus[0], 9, counts(9),
          "knight mobility by number of safe squares");
    score("MobilityBonus.Bishop", "Mobility", MobilityBonus[1], 14, counts(14),
          "bishop mobility by number of safe squares");
    score("MobilityBonus.Rook", "Mobility", MobilityBonus[2], 15, counts(15),
          "rook mobility by number of safe squares");
    score("MobilityBonus.Queen", "Mobility", MobilityBonus[3], 28, counts(28),
          "queen mobility by number of safe squares");
    // King safety
    integer("KingAttackWeights", "KingSafety", KingAttackWeights, PIECE_TYPE_NB - 2, pieces,
            "king danger units per attacker, by piece type");
    integer("SafeCheck", "KingSafety", &SafeCheck[0][0], 2 * (PIECE_TYPE_NB - 2),
            {"none", "none_multi", "pawn", "pawn_multi", "knight", "knight_multi", "bishop",
             "bishop_multi", "rook", "rook_multi", "queen", "queen_multi"},
            "king danger units of a safe check (one / several)");
    integer("KingDanger", "KingSafety", KingDanger, KD_NB,
            {"weak_ring", "unsafe_checks", "blockers", "king_attacks", "flank_attack", "no_queen",
             "knight_defender", "shelter", "flank_defense", "offset"},
            "coefficients of the king danger formula");
    score("PawnlessFlank", "KingSafety", &PawnlessFlank, 1, {}, "king on a flank without pawns");
    score("FlankAttacks", "KingSafety", &FlankAttacks, 1, {}, "per attack on the king flank");
    // Threats
    score("ThreatByMinor", "Threats", ThreatByMinor, PIECE_TYPE_NB - 2, pieces,
          "minor piece attacking a unit, by attacked type");
    score("ThreatByRook", "Threats", ThreatByRook, PIECE_TYPE_NB - 2, pieces,
          "rook attacking a weak unit, by attacked type");
    score("ThreatByKing", "Threats", &ThreatByKing, 1, {}, "king attacking a weak unit");
    score("Hanging", "Threats", &Hanging, 1, {}, "weak unit left undefended");
    score("WeakQueenProtection", "Threats", &WeakQueenProtection, 1, {},
          "weak unit defended only by the queen");
    score("RestrictedPiece", "Threats", &RestrictedPiece, 1, {}, "square denied to enemy pieces");
    score("ThreatBySafePawn", "Threats", &ThreatBySafePawn, 1, {}, "safe pawn attacking a piece");
    score("ThreatByPawnPush", "Threats", &ThreatByPawnPush, 1, {},
          "pawn push threatening a piece");
    score("KnightOnQueen", "Threats", &KnightOnQueen, 1, {}, "knight threat against the queen");
    score("SliderOnQueen", "Threats", &SliderOnQueen, 1, {}, "slider threat against the queen");
    // Space
    integer("SpaceThreshold", "Space", &SpaceThreshold, 1, {},
            "non-pawn material below which space is not evaluated");
}
}  // namespace Alexander