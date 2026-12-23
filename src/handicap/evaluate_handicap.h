/*
  Alexander, a UCI chess playing engine derived from Stockfish
  Copyright (C) 2004-2026 The Alexander developers (see AUTHORS file)

  Alexander is free software: you can redistribute it and/or modify
  it under the terms of the GNU General Public License as published by
  the Free Software Foundation, either version 3 of the License, or
  (at your option) any later version.

  Alexander is distributed in the hope that it will be useful,
  but WITHOUT ANY WARRANTY; without even the implied warranty of
  MERCHANTABILITYB or FITNESS FOR A PARTICULAR PURPOSE.  See the
  GNU General Public License for more details.

  You should have received a copy of the GNU General Public License
  along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#ifndef EVALUATE_HANDICAP_H_INCLUDED
#define EVALUATE_HANDICAP_H_INCLUDED

#include <string>
#include "../types.h"
#include <cstdint>
#include "../wdl/win_probability.h"
namespace Alexander {

class Position;
class OptionsMap;  //for classical

//handicap mode begin
// Evaluation weights, initialized from UCI options.
// NOT in an anonymous namespace: there every .cpp file that includes this header gets
// its own private copy of Weights, so loadAvatar() (evaluate_handicap.cpp) filled one
// copy and the evaluation (evaluate.cpp) kept reading another, still at 100: the avatar
// file was loaded "successfully" and had no effect on the play.
// 'inline' (C++17) gives one single shared array to the whole program.
enum {
    MATERIAL_INDEX = 0,
    IMBALANCE_INDEX,
    PAWN_STRUCTURE_INDEX,
    KNIGHT_INDEX,
    BISHOP_INDEX,
    ROOK_INDEX,
    QUEEN_INDEX,
    MOBILITY_INDEX,
    KING_SAFETY_INDEX,
    THREATS_INDEX,
    PASSED_PAWN_INDEX,
    SPACE_INDEX,
    WINNABLE_INDEX,
    SCHOOL_INDEX,  // [SC:ontology] principles of the active chess school
    AVATAR_NB
};
struct Weight {
    std::string mgName;
    std::string egName;
    int         mg, eg;
};
inline Weight Weights[AVATAR_NB] = {{"Material(mg)", "Material(eg)", 100, 100},
                                    {"Imbalance(mg)", "Imbalance(eg)", 100, 100},
                                    {"PawnStructure(mg)", "PawnStructure(eg)", 100, 100},
                                    {"Knight(mg)", "Knight(eg)", 100, 100},
                                    {"Bishop(mg)", "Bishop(eg)", 100, 100},
                                    {"Rook(mg)", "Rook(eg)", 100, 100},
                                    {"Queen(mg)", "Queen(eg)", 100, 100},
                                    {"Mobility(mg)", "Mobility(eg)", 100, 100},
                                    {"KingSafety(mg)", "KingSafety(eg)", 100, 100},
                                    {"Threats(mg)", "Threats(eg)", 100, 100},
                                    {"PassedPawns(mg)", "PassedPawns(eg)", 100, 100},
                                    {"Space(mg)", "Space(eg)", 100, 100},
                                    {"Winnable(mg)", "Winnable(eg)", 100, 100},
                                    {"School(mg)", "School(eg)", 100, 100}};

// [SC:ontology] Weights of the concepts of the active chess school (ontology/ontology.cpp), percent,
// [index][MG/EG]: the product of the weights of the concept and of its ancestors. They multiply
// the avatar weights above; with the base ontology they are all 100 and the evaluation is the
// original one (x * 100 / 100 == x).
inline int ConceptWeights[AVATAR_NB][2] = {
  {100, 100}, {100, 100}, {100, 100}, {100, 100}, {100, 100}, {100, 100}, {100, 100},
  {100, 100}, {100, 100}, {100, 100}, {100, 100}, {100, 100}, {100, 100}, {100, 100}};
template<Phase P>
inline Value apply_weight(Value v, int wi) {
    if constexpr (P == MG)
        return v * Weights[wi].mg / 100 * ConceptWeights[wi][MG] / 100;
    else if constexpr (P == EG)
        return v * Weights[wi].eg / 100 * ConceptWeights[wi][EG] / 100;
}

inline ScoreForClassical apply_weights(ScoreForClassical s, int wi) {
    return make_score(apply_weight<MG>(mg_value(s), wi), apply_weight<EG>(eg_value(s), wi));
}

namespace Eval {
const int MIN_ELO = 1320;
// Definizione delle costanti
constexpr int ABSOLUTE_BEGINNER_MAX_ELO = 1400;
constexpr int BEGINNER_MAX_ELO          = 1999;
constexpr int INTERMEDIATE_MAX_ELO      = 2199;
constexpr int ADVANCED_MAX_ELO          = 2399;

constexpr double COMPLEX_POSITION_MULTIPLIER = 1.2;

constexpr int MIN_ERROR_MAGNITUDE_BEGINNER     = 1500;
constexpr int MAX_ERROR_MAGNITUDE_BEGINNER     = 3000;
constexpr int MIN_ERROR_MAGNITUDE_INTERMEDIATE = 800;
constexpr int MAX_ERROR_MAGNITUDE_INTERMEDIATE = 2000;
constexpr int MIN_ERROR_MAGNITUDE_ADVANCED     = 1000;
constexpr int MAX_ERROR_MAGNITUDE_ADVANCED     = 2300;
constexpr int MIN_ERROR_MAGNITUDE_EXPERT       = 250;
constexpr int MAX_ERROR_MAGNITUDE_EXPERT       = 500;

// 🔹 Values to manage errors in opening for the various elo levels
constexpr int OPENING_PHASE_PLY_BEGINNER_LOW  = 10;  // Beginner (1320-1500) begin errors
constexpr int OPENING_PHASE_PLY_BEGINNER_HIGH = 20;  // Beginner (1500-1999) begin evident errors
constexpr int OPENING_PHASE_PLY_INTERMEDIATE =
  25;                                           // Intermediate (2000-2199) begin strategic errors
constexpr int OPENING_PHASE_PLY_ADVANCED = 30;  // Advanced (2200-2399) errors reduction
constexpr int OPENING_PHASE_PLY_EXPERT   = 30;  // Expert (2400+) almost no errors

// 🔹 Opening error reduction factors
constexpr double ERROR_REDUCTION_BEGINNER_LOW_START  = 6.0;
constexpr double ERROR_REDUCTION_BEGINNER_LOW_MIDDLE = 4.0;
constexpr double ERROR_REDUCTION_BEGINNER_LOW_LATE   = 3.0;
constexpr double ERROR_REDUCTION_BEGINNER_HIGH_START = 4.0;
constexpr double ERROR_REDUCTION_BEGINNER_HIGH_LATE  = 2.0;
constexpr double ERROR_REDUCTION_INTERMEDIATE_START  = 3.5;
constexpr double ERROR_REDUCTION_INTERMEDIATE_LATE   = 2.5;
constexpr double ERROR_REDUCTION_ADVANCED_START      = 4.0;
constexpr double ERROR_REDUCTION_ADVANCED_LATE       = 2.0;
constexpr double ERROR_REDUCTION_EXPERT              = 4.0;

const int MAX_ELO = 3190;

struct HandicapConfig {
    bool limitStrength;
    bool pawnsToEvaluate;
    bool winnableToEvaluate;
    bool imbalancesToEvaluate;
    bool simulateHumanBlunders;
    bool handicappedDepth;
    int  uciElo;
    HandicapConfig() :
        limitStrength(false),
        pawnsToEvaluate(true),
        winnableToEvaluate(true),
        imbalancesToEvaluate(true),
        simulateHumanBlunders(false),
        handicappedDepth(false),
        uciElo(MAX_ELO) {}
};

// Variabile globale per configurare la modalità handicap
extern HandicapConfig handicapConfig;

// Blunder profile of an avatar: optional lines of the .avt file, values 0-100 like the weights.
//   Blunders(<phase>,<zone>)  standard deviation, in centipawns, of the error added to every
//                             evaluation of a position of that phase and zone:
//                             phase from the Smirnov index material^2 / (3 * (plies + 1)), as in
//                             the card of the avatar analyzer: opening from 40, middlegame from 10,
//                             endgame below 10 (material: pawn 1, knight and bishop 3, rook 5, queen 9);
//                             zone group from the win probability of the side to move: Petrosian up
//                             to LOW_PETROSIAN_MAX, Tal above CAPABLANCA_TAL_MAX, Capablanca between.
//   Blunders(depth)           plies added to the Handicapped Depth: the strength comes from these
//                             errors, so the search can be deeper than the one of the Elo.
// The profile is used only with UCI_LimitStrength and "Simulate human blunders": in place of the
// errors computed from the Elo. An avatar file without these lines plays exactly as before.
enum BlunderPhase {
    BLUNDER_OPENING,
    BLUNDER_MIDDLEGAME,
    BLUNDER_ENDGAME,
    BLUNDER_PHASE_NB
};
enum BlunderZone {
    BLUNDER_PETROSIAN,
    BLUNDER_CAPABLANCA,
    BLUNDER_TAL,
    BLUNDER_ZONE_NB
};
struct BlunderProfile {
    bool active                                       = false;
    int  amplitude[BLUNDER_PHASE_NB][BLUNDER_ZONE_NB] = {};  // centipawns
    int  extraDepth                                   = 0;
};
inline BlunderProfile blunderProfile;
// Plies to add to the Handicapped Depth: those of the profile when it is in use, otherwise 0
int blunder_profile_extra_depth();
BlunderPhase blunder_phase(const Position& pos);  // phase of a position, as the avatar analyzer
BlunderZone  blunder_zone(uint8_t wp);            // zone group of a win probability (0-100)

// Errors of the player chosen at the root: optional lines of the .avt file, in place of the Blunders lines
//   Errors(<phase>,<zone>)=<inaccuracies>,<mistakes>,<blunders>,<zones>
// for every phase and zone group of the Blunders lines: the errors of the player every 100 moves that lose
// one Shashin zone against the best move (inaccuracies, ?! in the card), two (mistakes, ?) and three or more
// (blunders, ?? in the card), and the zones that one of his blunders loses on average (3 or more), as the
// avatar analyzer measures them in his annotated games. With
// UCI_LimitStrength and "Simulate human blunders" the avatar errs as often and as much: before a search it
// draws whether the move may be an error (with the highest rate of the phase of the position); that search
// gives every legal move its score up to the depth a player of its Elo calculates, then searches deeper only
// the moves that looked best there, the ones he would consider (MultiPV on them, shown as one line); after it,
// with the rate of the
// zone of the best move and the shares of the three kinds, it plays a move that loses that many zones, more
// often one that looked good at the depth a player of its Elo calculates (a blunder only if it did). The
// evaluation gets no noise. An avatar with Blunders lines and no Errors lines plays as before.
enum HumanErrorKind {
    HUMAN_ERROR_NONE,
    HUMAN_ERROR_INACCURACY,  // ?!  one zone
    HUMAN_ERROR_MISTAKE,     // ?   two zones
    HUMAN_ERROR_BLUNDER,     // ??  three zones or more
    HUMAN_ERROR_KIND_NB
};
struct HumanErrorProfile {
    bool   active                                         = false;
    double rate[BLUNDER_PHASE_NB][BLUNDER_ZONE_NB][3]     = {};  // every 100 moves: ?!, ?, ??
    double blunderZones[BLUNDER_PHASE_NB][BLUNDER_ZONE_NB] = {};  // zones lost by a ?? on average
};
inline HumanErrorProfile humanErrorProfile;
struct HumanErrorChoice {
    HumanErrorKind kind        = HUMAN_ERROR_NONE;
    int            targetZones = 0;  // zones the error loses: 1, 2, or those of a ??
};
constexpr int HUMAN_ERROR_MIN_PLY   = 8;   // the first four moves are theory, as in the avatar analyzer
constexpr int HUMAN_ERROR_MAX_LINES = 64;  // MultiPV of a search that may end with an error, up to the depth
                                           // of the player
constexpr int HUMAN_ERROR_CANDIDATES = 8;  // then the moves he considers (the best at his depth), searched on
// A blunder (three zones or more) is played only if, at the depth the player calculates, its win probability
// was at most this many points below the move that looked best there: he did not see it
constexpr int HUMAN_ERROR_PLAUSIBLE_POINTS = 30;
// Temperature, in points of win probability at that depth, of the choice among the moves of the kind drawn:
// a move that looked 10 points worse is chosen e^-2 times as often
constexpr double HUMAN_ERROR_TEMPERATURE = 5.0;

bool             human_errors_active();
bool             human_error_candidate(const Position& pos);  // drawn before the search
HumanErrorChoice human_error_draw(const Position& pos, Value bestScore);  // drawn after it
int              human_error_shallow_depth();  // the depth a player of the Elo calculates
double           human_error_random();         // uniform in [0, 1)
// Win probability of the side to move in half points (0-200: 2 * win + draw of the WDL model), the value
// that the avatar analyzer reads from "wdl" ((win + draw / 2) / 1000), and its Shashin zone (1-13)
int half_win_probability(Value v, const Position& pos);
int shashin_zone_number(int halfWinProbability);

void   loadAvatar(const std::string& fname);  //avatar
void   initHandicapMode(const OptionsMap&);   //handicap mode
double compute_position_complexity(const Position& pos);
bool   should_apply_perturbation(int uciElo, const Position& pos);
Value  get_perturbated_value(const Position& pos, Value baseEvaluation);
Value  get_handicap_value(Value baseEvaluation, int uciElo, const Position& pos);
struct MinMax {
    Value min_value;
    Value max_value;
};
extern std::vector<MinMax> min_max_threshold;
uint8_t                    get_handicap_max_win_probability(uint8_t wp);
uint8_t                    get_handicap_min_win_probability(uint8_t wp);
double                     computeAdjustedComplexityFactor(int uciElo, const Position& pos);
void                       initHandicapMinMaxValueThresholds();
int                        get_dynamic_phase_limit(int uciElo, bool isOpening);
double                     get_error_coefficient(int uciElo);
//true handicap mode end

}  // namespace Eval

}  // namespace Alexander

#endif  // #ifndef EVALUATE_HANDICAP_H_INCLUDED
