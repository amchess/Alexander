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

#include "evaluate_handicap.h"

#include <algorithm>
#include <fstream>
#include <iostream>
#include "../misc.h"
#include "../shashin/shashin_position.h"
#include "../types.h"
#include "../uci.h"
#include "../ucioption.h"
#include "../bitboard.h"
#include <string>
#include <ctime>
#include "../movegen.h"
#include "../shashin/shashin_types.h"
#include "../shashin/shashin_manager.h"
#include <random>  //from Handicap mode
#include <cmath>
#include <array>   // included for std::array
#include <cstdint>
#include <sstream>
#include <vector>

namespace Alexander {

namespace Eval {

HandicapConfig handicapConfig;

// Thread-local random number generator
static thread_local std::mt19937_64 tls_rng(std::random_device{}());

std::vector<MinMax> min_max_threshold;

// ====================================================================
// FUNZIONI ORIGINALI GLOBALI (Fuori dal namespace anonimo!)
// ====================================================================

double get_error_coefficient(int uciElo) {
    auto sigmoid = [](double x, double midpoint, double scale) -> double {
        return 1.0 / (1.0 + std::exp((x - midpoint) / (scale * 1.2)));
    };

    if (uciElo <= ABSOLUTE_BEGINNER_MAX_ELO)
        return sigmoid(uciElo, MIN_ELO, 100.0);
    else if (uciElo <= BEGINNER_MAX_ELO)
        return sigmoid(uciElo, ABSOLUTE_BEGINNER_MAX_ELO, 150.0);
    else if (uciElo <= INTERMEDIATE_MAX_ELO)
        return sigmoid(uciElo, BEGINNER_MAX_ELO, 200.0);
    else if (uciElo <= ADVANCED_MAX_ELO)
        return sigmoid(uciElo, INTERMEDIATE_MAX_ELO, 250.0);
    else
        return sigmoid(uciElo, ADVANCED_MAX_ELO, 300.0);
}

int get_dynamic_phase_limit(int uciElo, bool isOpening) {
    return std::clamp(
      isOpening ? (10 + (uciElo - 1400) / 200 * 5) : (30 + (uciElo - 1400) / 200 * 10), 10, 75);
}

constexpr std::array<uint8_t, 12> maxWinProbabilities = {
  MIDDLE_HIGH_TAL_MAX,      MIDDLE_TAL_MAX,       MIDDLE_LOW_TAL_MAX,        LOW_TAL_MAX,
  CAPABLANCA_TAL_MAX,       CAPABLANCA_MAX,       CAPABLANCA_PETROSIAN_MAX,  LOW_PETROSIAN_MAX,
  MIDDLE_LOW_PETROSIAN_MAX, MIDDLE_PETROSIAN_MAX, MIDDLE_HIGH_PETROSIAN_MAX, HIGH_PETROSIAN_MAX};

uint8_t get_handicap_max_win_probability(uint8_t wp) {
    auto it = std::lower_bound(maxWinProbabilities.begin(), maxWinProbabilities.end(), wp,
                               std::greater<>());
    // wp below the last threshold: lower_bound() returns end(), never read *(it + 1) there
    return (it < maxWinProbabilities.end() - 1) ? *(it + 1)
                                                : static_cast<uint8_t>(HIGH_PETROSIAN_MAX);
}

constexpr std::array<uint8_t, 12> minWinProbabilities = {
  HIGH_PETROSIAN_MAX, MIDDLE_HIGH_PETROSIAN_MAX, MIDDLE_PETROSIAN_MAX, MIDDLE_LOW_PETROSIAN_MAX,
  LOW_PETROSIAN_MAX,  CAPABLANCA_PETROSIAN_MAX,  CAPABLANCA_MAX,       CAPABLANCA_TAL_MAX,
  LOW_TAL_MAX,        MIDDLE_LOW_TAL_MAX,        MIDDLE_TAL_MAX,       MIDDLE_HIGH_TAL_MAX};

uint8_t get_handicap_min_win_probability(uint8_t wp) {
    for (size_t i = 0; i < minWinProbabilities.size() - 2; ++i)
    {
        if (wp <= minWinProbabilities[i])
            return minWinProbabilities[i + 1] + 1;
    }
    return MIDDLE_HIGH_TAL_MAX + 1;
}

void initHandicapMinMaxValueThresholds() {
    min_max_threshold.resize(WDLModel::MAX_WIN_PROBABILITY + 1, {4000, -4000});
    for (int wp = 0; wp <= WDLModel::MAX_WIN_PROBABILITY; ++wp)
    {
        int     minValue = 4000;
        int     maxValue = -4000;
        uint8_t max_wp   = get_handicap_max_win_probability(wp);
        uint8_t min_wp   = get_handicap_min_win_probability(wp);

        for (int materialClamp = 17; materialClamp <= 78; ++materialClamp)
        {
            for (int valueClamp = 4000; valueClamp >= -4000; --valueClamp)
            {
                if (WDLModel::get_win_probability_by_material(valueClamp, materialClamp) == max_wp)
                {
                    if (valueClamp > maxValue)
                    {
                        maxValue = valueClamp;
                    }
                }
                if (WDLModel::get_win_probability_by_material(valueClamp, materialClamp) == min_wp)
                {
                    if (valueClamp < minValue)
                    {
                        minValue = valueClamp;
                    }
                }
            }
        }

        min_max_threshold[wp] = {minValue, maxValue};
    }
}


// ====================================================================
// FUNZIONI HELPER LOCALI (Inizio Namespace Anonimo)
// ====================================================================
namespace {

// Funzione Helper locale: Bitboard veloci
bool isPawnNearPromotion(const Position& pos) {
    return (pos.pieces(WHITE, PAWN) & (Rank5BB | Rank6BB | Rank7BB))
        || (pos.pieces(BLACK, PAWN) & (Rank2BB | Rank3BB | Rank4BB));
}

// Funzione Helper locale: Ottimizzata
bool isComplex(const Position& pos) {
    // 1. Pedoni vicini alla promozione (Velocissimo)
    if (isPawnNearPromotion(pos))
        return true;

    // 2. Pericolo Re (Indipendente da Shashin: controlliamo se il Re è sotto scacco ora)
    if (pos.checkers())
        return true;

    // 3. Materiale Alto (Velocissimo)
    bool highMaterial = (pos.non_pawn_material(WHITE) + pos.non_pawn_material(BLACK)) > 2400;

    // 4. Mosse Legali (LENTO - Viene eseguito solo se tutto il resto è falso)
    // Ottimizzazione Short-Circuit: MoveList viene generata solo qui.
    if (highMaterial)
    {
        return MoveList<LEGAL>(pos).size() >= 25;
    }

    return false;
}

// ====================================================================
// FUNZIONI OTTIMIZZATE (Spostate nel namespace anonimo per evitare warning)
// ====================================================================

// Function to compute the adjusted complexity factor based on Elo and game phase
// OPTIMIZED: Accepts pre-calculated isPosComplex
double computeAdjustedComplexityFactor(int uciElo, const Position& pos, bool isPosComplex) {
    // Complexity factor based on position
    double complexityFactor = isPosComplex ? 1.0 : 0.5;

    // Factor based on Elo (lower Elo => higher weight for complexity)
    double eloFactor = std::clamp(1.0 - (uciElo - MIN_ELO) / 1870.0, 0.3, 1.0);

    // Factor for opening phase (less complexity weight in early moves)
    double openingFactor = std::clamp(1.0 - (pos.game_ply() / 40.0), 0.3, 1.0);

    // Adjust complexity factor using Elo and opening phase
    return complexityFactor * openingFactor * eloFactor;
}

// Function to decide whether to apply perturbation based on Elo, material, and position complexity
// OPTIMIZED: Accepts pre-calculated isPosComplex
bool should_apply_perturbation(int uciElo, const Position& pos, bool isPosComplex) {
    double complexityFactor = computeAdjustedComplexityFactor(uciElo, pos, isPosComplex);
    int    material         = pos.count<PAWN>() + 3 * pos.count<KNIGHT>() + 3 * pos.count<BISHOP>()
                 + 5 * pos.count<ROOK>() + 9 * pos.count<QUEEN>();
    int materialClamp = std::clamp(material, 17, 78);

    struct EloRange {
        int MIN_ELO, MAX_ELO;
        int baseThreshold, minThreshold;
    };

    constexpr EloRange eloRanges[] = {{MIN_ELO, BEGINNER_MAX_ELO, 99, 90},
                                      {BEGINNER_MAX_ELO + 1, INTERMEDIATE_MAX_ELO, 98, 85},
                                      {INTERMEDIATE_MAX_ELO + 1, ADVANCED_MAX_ELO, 95, 75},
                                      {ADVANCED_MAX_ELO + 1, MAX_ELO, 75, 55}};

    for (const auto& range : eloRanges)
    {
        if (uciElo >= range.MIN_ELO && uciElo <= range.MAX_ELO)
        {
            // Se l'elo è esattamente il massimo della fascia, nessuna perturbazione
            if (uciElo == range.MAX_ELO)
                return false;

            // Transizione graduale con una sigmoide invece di lineare
            double midElo = (range.MIN_ELO + range.MAX_ELO) / 2.0;
            double t      = 1.0 / (1.0 + std::exp(-(uciElo - midElo) / 50.0));

            int baseThreshold = range.baseThreshold * (1 - t) + range.minThreshold * t;

            // Fattori di aggiustamento per la posizione
            int complexityAdjustment = static_cast<int>(complexityFactor * 10);
            int materialAdjustment   = (materialClamp - 17) / 6;

            int finalThreshold = std::max(range.minThreshold, baseThreshold - complexityAdjustment
                                                                - materialAdjustment);

            return std::uniform_int_distribution<>(0, 100)(tls_rng) < finalThreshold;
        }
    }

    return false;  // Non dovrebbe mai succedere
}


// OPTIMIZED: Accepts pre-calculated complexPosition boolean
Value get_handicap_value(Value           baseEvaluation,
                         int             uciElo,
                         const Position& pos,
                         bool            complexPosition) {

    // Logic for error ranges
    struct HandicapErrorRange {
        int minErrorMagnitude;
        int maxErrorMagnitude;
    };

    static const HandicapErrorRange handicapErrorRanges[] = {
      {MIN_ERROR_MAGNITUDE_BEGINNER, MAX_ERROR_MAGNITUDE_BEGINNER},
      {MIN_ERROR_MAGNITUDE_INTERMEDIATE, MAX_ERROR_MAGNITUDE_INTERMEDIATE},
      {MIN_ERROR_MAGNITUDE_ADVANCED, MAX_ERROR_MAGNITUDE_ADVANCED},
      {MIN_ERROR_MAGNITUDE_EXPERT, MAX_ERROR_MAGNITUDE_EXPERT}};

    HandicapErrorRange selectedRange;
    if (uciElo <= BEGINNER_MAX_ELO)
        selectedRange = handicapErrorRanges[0];
    else if (uciElo <= INTERMEDIATE_MAX_ELO)
        selectedRange = handicapErrorRanges[1];
    else if (uciElo <= ADVANCED_MAX_ELO)
        selectedRange = handicapErrorRanges[2];
    else
        selectedRange = handicapErrorRanges[3];

    // **Gradual transition with sigmoid to reduce the error near the max elo**
    int eloMin = (uciElo <= BEGINNER_MAX_ELO)     ? MIN_ELO
               : (uciElo <= INTERMEDIATE_MAX_ELO) ? BEGINNER_MAX_ELO
               : (uciElo <= ADVANCED_MAX_ELO)     ? INTERMEDIATE_MAX_ELO
                                                  : ADVANCED_MAX_ELO;
    int eloMax = (uciElo <= BEGINNER_MAX_ELO)     ? BEGINNER_MAX_ELO
               : (uciElo <= INTERMEDIATE_MAX_ELO) ? INTERMEDIATE_MAX_ELO
               : (uciElo <= ADVANCED_MAX_ELO)     ? ADVANCED_MAX_ELO
                                                  : MAX_ELO;

    double progress = 1.0 / (1.0 + std::exp(-(uciElo - (eloMin + eloMax) / 2.0) / 50.0));

    // **Error coefficient to apply based on the elo**
    double errorCoefficient = get_error_coefficient(uciElo) * (1.0 - progress);

    int minError = static_cast<int>(selectedRange.minErrorMagnitude * errorCoefficient);
    int maxError = static_cast<int>(selectedRange.maxErrorMagnitude * errorCoefficient);

    // Safety swap if ranges are inverted
    if (minError > maxError)
        std::swap(minError, maxError);

    std::uniform_int_distribution<> errorDis(minError, maxError);
    int                             errorMagnitude = errorDis(tls_rng);

    // **Amplify the error in complex positions**
    if (complexPosition)
        errorMagnitude = static_cast<int>(errorMagnitude * COMPLEX_POSITION_MULTIPLIER);

    // **Gradual reduction based on the game phase**
    int gamePly         = pos.game_ply();
    int openingLimit    = get_dynamic_phase_limit(uciElo, true);
    int middlegameLimit = get_dynamic_phase_limit(uciElo, false);

    if (gamePly < openingLimit)
    {
        std::uniform_int_distribution<> openingDis(-errorMagnitude / 3, errorMagnitude / 3);
        errorMagnitude += openingDis(tls_rng);
    }
    else if (gamePly <= middlegameLimit)
    {
        std::uniform_int_distribution<> middlegameDis(-errorMagnitude / 4, errorMagnitude / 4);
        errorMagnitude += middlegameDis(tls_rng);
    }
    else
    {
        std::uniform_int_distribution<> endgameDis(-errorMagnitude / 3, errorMagnitude / 3);
        errorMagnitude -= endgameDis(tls_rng);

        //gradual reduction
        double endgameFactor = (uciElo <= BEGINNER_MAX_ELO)     ? 4.0
                             : (uciElo <= INTERMEDIATE_MAX_ELO) ? 3.2
                             : (uciElo <= ADVANCED_MAX_ELO)     ? 2.3
                                                                : 1.5;
        errorMagnitude       = static_cast<int>(errorMagnitude * endgameFactor);
    }

    // **Random decision about the error direction**
    std::uniform_int_distribution<> decisionDis(0, 99);
    bool increaseEvaluation = (decisionDis(tls_rng) < (uciElo < 1600 ? 15 : 5));

    baseEvaluation += (increaseEvaluation ? errorMagnitude : -errorMagnitude);

    // **Clamp final to ensure the value remains valid**
    // The thresholds of a win probability class come from the adjacent classes, so they are
    // usually inverted (min_value > max_value): std::clamp() with lo > hi is undefined (it
    // aborts in debug builds) and in release it moved the value to one of the two bounds.
    // Clamp to the band between the two thresholds, whatever their order.
    uint8_t    wp     = WDLModel::get_win_probability(baseEvaluation, pos);
    const auto bounds = std::minmax(min_max_threshold[wp].min_value, min_max_threshold[wp].max_value);
    baseEvaluation    = std::clamp(baseEvaluation, bounds.first, bounds.second);

    return baseEvaluation;
}

}  // End Anonymous Namespace (the blunder profile below is used by the errors chosen at the root too)

// Phase of a position as in the card of the avatar analyzer (Smirnov index material^2 / (3 * (plies + 1)):
// opening from 40, middlegame from 10, endgame below 10), integer form of the same thresholds
BlunderPhase blunder_phase(const Position& pos) {
    const int material = pos.count<PAWN>() + 3 * pos.count<KNIGHT>() + 3 * pos.count<BISHOP>()
                       + 5 * pos.count<ROOK>() + 9 * pos.count<QUEEN>();
    const int plies = pos.game_ply() + 1;
    return material * material >= 120 * plies ? BLUNDER_OPENING
         : material * material >= 30 * plies  ? BLUNDER_MIDDLEGAME
                                              : BLUNDER_ENDGAME;
}

// Zone group of a win probability of the side to move
BlunderZone blunder_zone(uint8_t wp) {
    return wp <= LOW_PETROSIAN_MAX ? BLUNDER_PETROSIAN
         : wp <= CAPABLANCA_TAL_MAX ? BLUNDER_CAPABLANCA
                                    : BLUNDER_TAL;
}

namespace {

// Error of the avatar's blunder profile: normal, with the standard deviation of the phase and zone
// of the position (centipawns), larger in complex positions; final clamp as for the errors of the Elo.
// Every evaluation gets it: the amplitudes are calibrated on the errors of the player.
Value get_profile_value(Value baseEvaluation, const Position& pos, bool complexPosition) {
    const uint8_t wp = WDLModel::get_win_probability(baseEvaluation, pos);
    double sigma = blunderProfile.amplitude[blunder_phase(pos)][blunder_zone(wp)] * double(PawnValue) / 100.0;
    if (sigma <= 0.0)
        return baseEvaluation;
    if (complexPosition)
        sigma *= COMPLEX_POSITION_MULTIPLIER;

    std::normal_distribution<double> errorDis(0.0, sigma);
    baseEvaluation += Value(std::lround(errorDis(tls_rng)));

    const uint8_t wpAfter = WDLModel::get_win_probability(baseEvaluation, pos);
    const auto    bounds =
      std::minmax(min_max_threshold[wpAfter].min_value, min_max_threshold[wpAfter].max_value);
    return std::clamp(baseEvaluation, bounds.first, bounds.second);
}

}  // End Anonymous Namespace (Qui finiscono tutte le helper private)


// ====================================================================
// FUNZIONI PUBBLICHE (Queste DEVONO essere visibili)
// ====================================================================

// Main function (Orchestrator)
Value get_perturbated_value(const Position& pos, Value baseEvaluation) {
    // The errors of the player chosen at the root (Errors lines of the avatar) replace every noise of the
    // evaluation: the search is the one of the avatar, and some of its moves are the errors of the player
    if (humanErrorProfile.active)
        return baseEvaluation;

    // 1. Calculate Complexity ONCE here (Expensive part)
    bool isPosComplex = isComplex(pos);

    // The avatar brings the errors of its player: they replace those computed from the Elo
    if (blunderProfile.active)
        return get_profile_value(baseEvaluation, pos, isPosComplex);

    // 2. Pass the result down to avoid re-calculation
    if (should_apply_perturbation(handicapConfig.uciElo, pos, isPosComplex))
    {
        baseEvaluation =
          get_handicap_value(baseEvaluation, handicapConfig.uciElo, pos, isPosComplex);
    }

    return baseEvaluation;
}


// init the true handicap mode
void initHandicapMode(const OptionsMap& options) {
    //true handicap mode begin
    handicapConfig.limitStrength = options["UCI_LimitStrength"] || options["LimitStrength_CB"];
    handicapConfig.uciElo        = handicapConfig.limitStrength
                                   ? std::min({(int) options["UCI_Elo"], (int) options["ELO_CB"], MAX_ELO})
                                   : MAX_ELO;
    handicapConfig.pawnsToEvaluate =
      handicapConfig.limitStrength ? (handicapConfig.uciElo > BEGINNER_MAX_ELO) : 1;
    handicapConfig.winnableToEvaluate =
      handicapConfig.limitStrength ? (handicapConfig.uciElo > INTERMEDIATE_MAX_ELO) : 1;
    handicapConfig.imbalancesToEvaluate =
      handicapConfig.limitStrength ? (handicapConfig.uciElo > ADVANCED_MAX_ELO) : 1;
    handicapConfig.simulateHumanBlunders =
      handicapConfig.limitStrength ? (bool) options["Simulate human blunders"] : false;
    handicapConfig.handicappedDepth = options["Handicapped Depth"];
    initHandicapMinMaxValueThresholds();
    //true handicap mode end
}

// load() reads avatar values
int blunder_profile_extra_depth() {
    return handicapConfig.limitStrength && handicapConfig.simulateHumanBlunders && blunderProfile.active
           ? blunderProfile.extraDepth
           : 0;
}

// ====================================================================
// Errors of the player chosen at the root (Errors lines of the avatar)
// ====================================================================

bool human_errors_active() {
    return handicapConfig.limitStrength && handicapConfig.simulateHumanBlunders
        && humanErrorProfile.active;
}

double human_error_random() { return std::uniform_real_distribution<double>(0.0, 1.0)(tls_rng); }

int half_win_probability(Value v, const Position& pos) {
    const WDLModel::WDL wdl = WDLModel::get_wdl(v, pos);
    return 2 * int(wdl.win) + int(wdl.draw);
}

int shashin_zone_number(int halfWinProbability) {
    // The upper bounds of the zones 1-12 (High Petrosian ... High-Middle Tal), in half points
    static constexpr int bounds[] = {2 * HIGH_PETROSIAN_MAX,       2 * MIDDLE_HIGH_PETROSIAN_MAX,
                                     2 * MIDDLE_PETROSIAN_MAX,     2 * MIDDLE_LOW_PETROSIAN_MAX,
                                     2 * LOW_PETROSIAN_MAX,        2 * CAPABLANCA_PETROSIAN_MAX,
                                     2 * CAPABLANCA_MAX,           2 * CAPABLANCA_TAL_MAX,
                                     2 * LOW_TAL_MAX,              2 * MIDDLE_LOW_TAL_MAX,
                                     2 * MIDDLE_TAL_MAX,           2 * MIDDLE_HIGH_TAL_MAX};
    for (int i = 0; i < 12; ++i)
        if (halfWinProbability <= bounds[i])
            return i + 1;
    return 13;  // High Tal
}

namespace {
// Errors every 100 moves of the zone group of the phase that errs most: the draw before the search
double human_error_phase_rate(BlunderPhase phase) {
    double rate = 0.0;
    for (int z = 0; z < BLUNDER_ZONE_NB; ++z)
    {
        const double* r = humanErrorProfile.rate[phase][z];
        rate            = std::max(rate, r[0] + r[1] + r[2]);
    }
    return std::min(rate, 100.0);
}

// "<inaccuracies>,<mistakes>,<blunders>[,<zones>]": errors every 100 moves (0-100, together at most
// 100) and the zones that a blunder loses (3-12, 3 when missing)
bool parse_human_errors(const std::string& text, double values[4]) {
    std::vector<double> numbers;
    std::stringstream   stream(text);
    std::string         token;
    while (std::getline(stream, token, ','))
    {
        const auto first = token.find_first_not_of(" \t\r");
        const auto last  = token.find_last_not_of(" \t\r");
        if (first == std::string::npos)
            return false;
        token = token.substr(first, last - first + 1);
        try
        {
            size_t used  = 0;
            double value = std::stod(token, &used);
            if (used != token.size() || !std::isfinite(value))
                return false;
            numbers.push_back(value);
        } catch (const std::exception&)
        {
            return false;
        }
    }
    if (numbers.size() < 3 || numbers.size() > 4)
        return false;
    double total = 0.0;
    for (int i = 0; i < 3; ++i)
    {
        if (numbers[i] < 0.0 || numbers[i] > 100.0)
            return false;
        total += numbers[i];
    }
    if (total > 100.0)
        return false;
    const double zones = numbers.size() == 4 ? numbers[3] : 3.0;
    if (zones < 3.0 || zones > 12.0)
        return false;
    values[0] = numbers[0];
    values[1] = numbers[1];
    values[2] = numbers[2];
    values[3] = zones;
    return true;
}
}  // namespace

bool human_error_candidate(const Position& pos) {
    if (!human_errors_active() || pos.game_ply() < HUMAN_ERROR_MIN_PLY)
        return false;
    const double rate = human_error_phase_rate(blunder_phase(pos)) / 100.0;
    return rate > 0.0 && human_error_random() < rate;
}

HumanErrorChoice human_error_draw(const Position& pos, Value bestScore) {
    HumanErrorChoice choice;
    if (!human_errors_active())
        return choice;

    const BlunderPhase phase = blunder_phase(pos);
    const int          h     = half_win_probability(bestScore, pos);
    const BlunderZone  zone  = h <= 2 * LOW_PETROSIAN_MAX  ? BLUNDER_PETROSIAN
                             : h <= 2 * CAPABLANCA_TAL_MAX ? BLUNDER_CAPABLANCA
                                                           : BLUNDER_TAL;
    const double*      r     = humanErrorProfile.rate[phase][zone];
    const double       total = r[0] + r[1] + r[2];
    const double       drawn = human_error_phase_rate(phase);

    // The search was drawn with the highest rate of the phase: it ends with an error with the rate of the
    // zone of its best move, so every zone errs as often as the player
    if (total <= 0.0 || drawn <= 0.0 || human_error_random() * drawn >= total)
        return choice;

    const double u = human_error_random() * total;
    if (u < r[0])
        choice = {HUMAN_ERROR_INACCURACY, 1};
    else if (u < r[0] + r[1])
        choice = {HUMAN_ERROR_MISTAKE, 2};
    else
    {
        // The zones of a ??: the average of the player, rounded at random so that the average stays
        const double zones = std::clamp(humanErrorProfile.blunderZones[phase][zone], 3.0, 12.0);
        const int    whole = int(zones);
        choice = {HUMAN_ERROR_BLUNDER, whole + (human_error_random() < zones - whole ? 1 : 0)};
    }
    return choice;
}

int human_error_shallow_depth() {
    // The depth a player calculates: 2 plies at 1320 Elo, 6 from 2250, 8 from 2750
    return std::clamp(1 + (handicapConfig.uciElo - 1000) / 250, 2, 8);
}

void loadAvatar(const std::string& fname) {

    // A new avatar brings its own blunder profile, or none
    blunderProfile    = BlunderProfile();
    humanErrorProfile = HumanErrorProfile();

    if (fname.empty())
    {
        std::cerr << "Avatar file name is empty. Skipping loading." << std::endl;
        return;
    }

    std::ifstream file(fname);
    if (!file)
    {
        std::cerr << "Warning: Unable to open avatar file: " << Util::map_path(fname)
                  << ". Proceeding without it." << std::endl;
        return;
    }

    using WeightsMap = std::map<std::string, int, CaseInsensitiveLess>;
    WeightsMap weightsProperties;
    // Errors(<phase>,<zone>) lines: four numbers, read after the weights
    std::map<std::string, std::string, CaseInsensitiveLess> errorLines;

    //Read weights from Avatar file into a map
    std::string line;
    while (std::getline(file, line))
    {

        size_t delimiterPos;
        if (line.empty() || line[0] == '#' || (delimiterPos = line.find('=')) == std::string::npos)
        {
            continue;  // Ignora righe vuote o commenti
        }

        std::string wName  = line.substr(0, delimiterPos);
        std::string wValue = line.substr(delimiterPos + 1);

        if (wName.compare(0, 7, "Errors(") == 0)
        {
            errorLines[wName] = wValue;
            continue;
        }

        try
        {
            int value = std::stoi(wValue);
            if (value < 0 || value > 100)
            {
                throw std::out_of_range("Value out of valid range (0-100)");
            }
            weightsProperties[wName] = value;
        } catch (const std::invalid_argument&)
        {
            std::cerr << "Warning: Avatar option '" << wName
                      << "' contains an invalid number: " << wValue << std::endl;
            continue;  // Salta questo valore e continua il caricamento
        } catch (const std::out_of_range&)
        {
            std::cerr << "Warning: Avatar option '" << wName
                      << "' has a value out of range: " << wValue << std::endl;
            continue;
        }
    }

    file.close();
    if (!fname.empty())
    {
        sync_cout << "info string Avatar file " << fname << " loaded successfully" << sync_endl;
    }
    //Assign to Weights array
    WeightsMap::const_iterator it;
    for (int i = 0; i < AVATAR_NB; ++i)
    {
        if ((it = weightsProperties.find(Weights[i].mgName)) != weightsProperties.end())
            Weights[i].mg = it->second;

        if ((it = weightsProperties.find(Weights[i].egName)) != weightsProperties.end())
            Weights[i].eg = it->second;
    }

    // Blunder profile (optional): Blunders(<phase>,<zone>) and Blunders(depth)
    static const char* phaseNames[BLUNDER_PHASE_NB] = {"opening", "middlegame", "endgame"};
    static const char* zoneNames[BLUNDER_ZONE_NB]   = {"Petrosian", "Capablanca", "Tal"};
    for (int p = 0; p < BLUNDER_PHASE_NB; ++p)
        for (int z = 0; z < BLUNDER_ZONE_NB; ++z)
            if ((it = weightsProperties.find(std::string("Blunders(") + phaseNames[p] + ","
                                             + zoneNames[z] + ")"))
                != weightsProperties.end())
            {
                blunderProfile.amplitude[p][z] = it->second;
                blunderProfile.active          = true;
            }
    if ((it = weightsProperties.find("Blunders(depth)")) != weightsProperties.end())
        blunderProfile.extraDepth = it->second;

    // Errors of the player chosen at the root (optional): Errors(<phase>,<zone>)=<inaccuracies>,<mistakes>,<blunders>,<zones>
    for (int p = 0; p < BLUNDER_PHASE_NB; ++p)
        for (int z = 0; z < BLUNDER_ZONE_NB; ++z)
        {
            const std::string key =
              std::string("Errors(") + phaseNames[p] + "," + zoneNames[z] + ")";
            const auto found = errorLines.find(key);
            if (found == errorLines.end())
                continue;
            double values[4] = {0.0, 0.0, 0.0, 3.0};
            if (!parse_human_errors(found->second, values))
            {
                std::cerr << "Warning: Avatar option '" << key
                          << "' needs <inaccuracies>,<mistakes>,<blunders>,<zones>: the errors every "
                             "100 moves that lose one, two, three or more zones (together at most 100) and "
                             "the zones that a blunder loses (3-12), not: "
                          << found->second << std::endl;
                continue;
            }
            for (int k = 0; k < 3; ++k)
                humanErrorProfile.rate[p][z][k] = values[k];
            humanErrorProfile.blunderZones[p][z] = values[3];
            humanErrorProfile.active             = true;
        }

    if (humanErrorProfile.active)
        sync_cout << "info string Avatar blunder profile loaded: the errors of the player, chosen at "
                     "the root (used with Simulate human blunders)"
                  << sync_endl;
    else if (blunderProfile.active)
        sync_cout << "info string Avatar blunder profile loaded (used with Simulate human blunders)"
                  << sync_endl;
}

}  // namespace Eval
}  // namespace Alexander