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

// [SC:ontology] The evaluation as an ontology (object model).
//
// The classical evaluation is split in two parts:
//
//  * the DETAILED part: the C++ algorithms of evaluate.cpp, pawns.cpp, material.cpp (how an
//    outpost, a king attack or a passed pawn is recognised). It never changes;
//  * the GENERIC part: the knowledge that the algorithms apply. It is described here as an
//    ontology, i.e. a tree of Concepts (Evaluation > Pieces > MinorPieces > Knights ...); every
//    concept owns
//      - Parameters   : the tunable constants of the detailed part (Outpost, PassedRank, ...),
//      - a Weight     : the importance of the concept (percent, middlegame/endgame),
//      - a verbal form: how the concept is put into words in the trace,
//      - Principles   : declarative rules "when <condition> then <score>, say <sentence>",
//                       written in the .ont language and evaluated at run time.
//
// The BASE ontology (built in) reproduces the engine exactly: no principles, every weight at
// 100%, every parameter at its original value. A CHESS SCHOOL (.ont file, UCI option
// "Chess School") specialises/extends it: it can re-weight concepts, change parameters, add new
// concepts and add new principles (e.g. the principles a GM extracted from Capablanca's games).
// A school can extend another school ("extends"), so the knowledge is layered:
//     base  <  Cuban school  <  Capablanca  <  Capablanca 1921 (World Championship match)
//
// The file format is documented in doc/ChessSchoolOntology.md; "ontology" at the UCI prompt
// prints the active ontology in the same format (with the base school: the base ontology).

#ifndef ONTOLOGY_H_INCLUDED
#define ONTOLOGY_H_INCLUDED

#include <cstdint>
#include <iosfwd>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "../types.h"
#include "../bitboard.h"

namespace Alexander {

class Position;
namespace Pawns {
struct Entry;
}
namespace Material {
struct Entry;
}

namespace Ontology {

// ------------------------------------------------------------------------------------------------
// Parameters: constants of the detailed part that a school may change
// ------------------------------------------------------------------------------------------------
enum class ParamKind {
    Score,  // ScoreForClassical: "mg eg" pair
    Int     // plain integer
};

struct Parameter {
    std::string              name;     // "Outpost", "MobilityBonus.Knight", "KingDanger"
    std::string              conceptId;  // owning concept
    std::string              doc;
    ParamKind                kind = ParamKind::Score;
    void*                    data = nullptr;  // ScoreForClassical[] or int[]
    int                      size = 1;
    std::vector<std::string> labels;  // optional names of the entries: "knight", "bishop"
    std::vector<int>         base;    // base values, flattened (Score: mg0 eg0 mg1 eg1 ...)

    int  index_of(const std::string& label) const;  // label or number, -1 if unknown
    void get(int i, int& mg, int& eg) const;
    void set(int i, int mg, int eg) const;
    void reset() const;
    bool changed() const;
};

// ------------------------------------------------------------------------------------------------
// Expressions of the .ont language (conditions, scales) compiled to a small tree
// ------------------------------------------------------------------------------------------------
enum class Side : uint8_t {
    Us,
    Them,
    White,
    Black
};

struct Expr {
    enum Op : uint8_t {
        Num,
        Feature,
        Neg,
        Not,
        Add,
        Sub,
        Mul,
        Div,
        Mod,
        Lt,
        Le,
        Gt,
        Ge,
        Eq,
        Ne,
        And,
        Or,
        Min,
        Max,
        Abs,
        Clamp,
        If
    };
    Op                                 op    = Num;
    int                                value = 0;  // Num: constant; Feature: feature id
    Side                               side  = Side::Us;
    std::vector<std::unique_ptr<Expr>> kids;
};

// ------------------------------------------------------------------------------------------------
// Feature vocabulary (sensors): the facts of a position that principles can talk about. They are
// computed by the detailed part (ont_features.cpp) from the data of the evaluation, lazily and
// only when a loaded principle uses them.
// ------------------------------------------------------------------------------------------------
struct EvalContext {
    const Position&        pos;
    const Pawns::Entry*    pe;
    const Material::Entry* me;
    const Bitboard (*attackedBy)[PIECE_TYPE_NB];  // [COLOR_NB][PIECE_TYPE_NB]
    const Bitboard*        attackedBy2;           // [COLOR_NB]
    const Bitboard*        kingRing;              // [COLOR_NB]
    const Bitboard*        mobilityArea;          // [COLOR_NB]
};

using FeatureFn = int (*)(const EvalContext&, Color us, Bitboard* where);

struct FeatureInfo {
    const char* name;
    bool        sided;  // takes a side argument (default: us)
    FeatureFn   fn;
    const char* doc;
};

const std::vector<FeatureInfo>& features();
int                             feature_id(const std::string& name);  // -1 if unknown

// ------------------------------------------------------------------------------------------------
// Concepts, principles, schools
// ------------------------------------------------------------------------------------------------
struct Concept {
    std::string              id;      // "Knights"
    std::string              parent;  // "MinorPieces" ("" for the root "Evaluation")
    std::string              name;    // human name
    std::string              doc;
    int                      weightIndex = -1;  // index in Weights[] (evaluate_handicap.h) or -1
    int                      term        = -1;  // Trace term used for its verbal form, or -1
    std::string              say;  // verbal form: {Leader} {leader} {Trailer} {value} {name}
    int                      weight[2] = {100, 100};  // school weight, percent (MG, EG)
    std::vector<std::string> params;
    bool                     builtin = true;
};

struct Principle {
    std::string           id;       // "CAPA-001"
    std::string           name;     // "Two bishops in open positions"
    std::string           conceptId;  // concept it belongs to
    std::string           whenText, scaleText, whereText;
    std::unique_ptr<Expr> when;   // nullptr: always
    std::unique_ptr<Expr> scale;  // nullptr: 1
    int                   whereFeature = -1;  // feature whose squares fill {where}
    Side                  whereSide    = Side::Us;
    int                   mg = 0, eg = 0;  // internal units
    std::string           say;
    std::string           source;  // game, book, chapter it was extracted from
    std::string           file;    // school file that defined it
    int                   wmg = 100, weg = 100;  // weight of its concept path, percent
};

struct School {
    std::string                           name = "Base";
    std::string                           author;
    std::string                           description;
    std::vector<std::string>              chain;  // files, base first
    std::vector<Concept>                  concepts;
    std::vector<std::unique_ptr<Principle>> principles;
    int                                   verbalThreshold = 15;  // cp, verbal form of concepts
    bool                                  isBase = true;
    // overridden parameter values: (param name, index, mg, eg)
    struct ParamSet {
        std::string name;
        int         index, mg, eg;
    };
    std::vector<ParamSet> paramSets;

    const Concept* find_concept(const std::string& id) const;
    Concept*       find_concept(const std::string& id);
};

// ------------------------------------------------------------------------------------------------
// Trace of the principles (filled only by the traced evaluation)
// ------------------------------------------------------------------------------------------------
struct Firing {
    const Principle* p;
    Color            c;
    int              mg, eg;  // internal units, after the scale
    int              scale;
    Bitboard         where;
};
extern std::vector<Firing> traceLog;

// ------------------------------------------------------------------------------------------------
// API
// ------------------------------------------------------------------------------------------------
// Registry of the parameters of the detailed part (filled by Eval::register_parameters())
void add_parameter(Parameter p);
const std::vector<Parameter>& parameters();
const Parameter*              parameter(const std::string& name);

void          init();  // builds the base ontology (call once, before the UCI loop)
void          load_school(const std::string& spec);  // "" / "base" / path of a .ont file
const School& active();
bool          has_principles();  // fast test for the evaluation

// Principles of the active school, for both sides (internal units, before the School weight).
// 'log': traced evaluation, the principles that apply are recorded in traceLog.
void evaluate_principles(const EvalContext& ctx, ScoreForClassical out[COLOR_NB], bool log);

// The active ontology in .ont syntax (base ontology when the base school is active)
void dump(std::ostream& os);

// Trace sections: the school's view (plain language) and the technical table of the principles
std::string verbalize(const Position& pos, int phase);
std::string technical(const Position& pos, int phase);

}  // namespace Ontology

}  // namespace Alexander

#endif  // #ifndef ONTOLOGY_H_INCLUDED
