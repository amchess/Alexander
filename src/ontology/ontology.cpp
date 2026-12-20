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

// [SC:ontology] Base ontology, chess schools (.ont files), principles and their verbal form.
// See ontology.h for the model and doc/ChessSchoolOntology.md for the file format.

#include "ontology.h"

#include <algorithm>
#include <atomic>
#include <cassert>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <functional>
#include <iomanip>
#include <iostream>
#include <set>
#include <sstream>

#include "../evaluate.h"
#include "../handicap/evaluate_handicap.h"
#include "../handicap/trace/trace.h"
#include "../misc.h"
#include "../uci.h"
#include "../wdl/win_probability.h"

namespace Alexander {

namespace Ontology {

std::vector<Firing> traceLog;

namespace {

std::vector<Parameter>               Params;
School                               BaseSchool;
std::vector<std::unique_ptr<School>> Schools;  // every school ever loaded stays alive: a search
                                               // thread may still be reading the previous one
std::atomic<const School*>           Active{&BaseSchool};

void info(const std::string& s) { sync_cout << "info string Chess School: " << s << sync_endl; }

// ================================================================================================
// Base ontology
// ================================================================================================
Concept make_concept(const char* id,
                     const char* parent,
                     const char* name,
                     int         weightIndex,
                     int         term,
                     const char* doc,
                     const char* say) {
    Concept c;
    c.id          = id;
    c.parent      = parent;
    c.name        = name;
    c.weightIndex = weightIndex;
    c.term        = term;
    c.doc         = doc;
    c.say         = say;
    return c;
}

void build_base_concepts(School& s) {
    using namespace Trace;
    s.concepts = {
      make_concept("Evaluation", "", "Static evaluation", -1, -1,
                   "Root of the ontology: everything the engine knows about a position", ""),
      make_concept("Material", "Evaluation", "Material and piece placement", MATERIAL_INDEX,
                   MATERIAL, "Material balance plus piece-square tables (psqt.cpp)",
                   "{Leader} is ahead in material and piece placement ({value} cp)."),
      make_concept("Imbalance", "Evaluation", "Material imbalance", IMBALANCE_INDEX, IMBALANCE,
                   "Second-order interaction of the material (material.cpp)",
                   "{Leader} has the more harmonious combination of pieces ({value} cp)."),
      make_concept("PawnStructure", "Evaluation", "Pawn structure", PAWN_STRUCTURE_INDEX, PAWN,
                   "Isolated, backward, doubled, connected pawns (pawns.cpp)",
                   "{Leader} has the healthier pawn structure ({value} cp)."),
      make_concept("PassedPawns", "PawnStructure", "Passed pawns", PASSED_PAWN_INDEX, PASSED,
                   "Passed and candidate pawns, with the help of the kings",
                   "{Leader}'s passed pawns are the more dangerous ({value} cp)."),
      make_concept("Pieces", "Evaluation", "Pieces", -1, -1,
                   "Placement of knights, bishops, rooks and queens", ""),
      make_concept("MinorPieces", "Pieces", "Minor pieces", -1, -1,
                   "Knights and bishops: outposts, shelter, distance from the king", ""),
      make_concept("Knights", "MinorPieces", "Knights", KNIGHT_INDEX, KNIGHT,
                   "Outposts and their reachability",
                   "{Leader}'s knights are better placed ({value} cp)."),
      make_concept("Bishops", "MinorPieces", "Bishops", BISHOP_INDEX, BISHOP,
                   "Bad bishops, long diagonals, x-rays",
                   "{Leader}'s bishops are the more effective ({value} cp)."),
      make_concept("MajorPieces", "Pieces", "Major pieces", -1, -1, "Rooks and queens", ""),
      make_concept("Rooks", "MajorPieces", "Rooks", ROOK_INDEX, ROOK,
                   "Open and closed files, rooks trapped by the king",
                   "{Leader}'s rooks have the better files ({value} cp)."),
      make_concept("Queens", "MajorPieces", "Queens", QUEEN_INDEX, QUEEN,
                   "Pins and discovered attacks against the queen",
                   "{Trailer}'s queen is exposed ({value} cp)."),
      make_concept("Mobility", "Evaluation", "Mobility", MOBILITY_INDEX, MOBILITY,
                   "Safe squares reached by the pieces",
                   "{Leader}'s pieces are the more active ({value} cp)."),
      make_concept("KingSafety", "Evaluation", "King safety", KING_SAFETY_INDEX, KING,
                   "Shelter, storm, attackers, safe checks", "{Leader}'s king is the safer ({value} cp)."),
      make_concept("Threats", "Evaluation", "Threats", THREATS_INDEX, THREAT,
                   "Attacks on enemy units, hanging pieces, threats to the queen",
                   "{Leader} has the more dangerous threats ({value} cp)."),
      make_concept("Space", "Evaluation", "Space", SPACE_INDEX, SPACE,
                   "Safe squares behind the pawn chain, in the opening and middlegame",
                   "{Leader} has more space ({value} cp)."),
      make_concept("Winnable", "Evaluation", "Winning chances", WINNABLE_INDEX, -1,
                   "Initiative and endgame scaling (who can still win)", ""),
      make_concept("School", "Evaluation", "Principles of the chess school", SCHOOL_INDEX,
                   SCHOOL, "Root of the concepts and principles added by chess schools",
                   "By the principles of this school, {Leader} stands better ({value} cp)."),
    };
    for (auto& p : Params)
        if (Concept* c = s.find_concept(p.conceptId))
            c->params.push_back(p.name);
}

// ================================================================================================
// Lexer and parser of the expressions
// ================================================================================================
struct Tok {
    enum Kind {
        End,
        Num,
        Ident,
        Op
    } kind;
    std::string text;
    int         num = 0;
};

std::vector<Tok> lex(const std::string& s, std::string& err) {
    std::vector<Tok> t;
    size_t           i = 0;
    while (i < s.size())
    {
        char c = s[i];
        if (std::isspace((unsigned char) c))
        {
            ++i;
            continue;
        }
        if (std::isdigit((unsigned char) c))
        {
            size_t j = i;
            while (j < s.size() && std::isdigit((unsigned char) s[j]))
                ++j;
            t.push_back({Tok::Num, s.substr(i, j - i), std::atoi(s.substr(i, j - i).c_str())});
            i = j;
            continue;
        }
        if (std::isalpha((unsigned char) c) || c == '_')
        {
            size_t j = i;
            while (j < s.size() && (std::isalnum((unsigned char) s[j]) || s[j] == '_'))
                ++j;
            t.push_back({Tok::Ident, s.substr(i, j - i)});
            i = j;
            continue;
        }
        static const char* ops2[] = {"<=", ">=", "==", "!=", "&&", "||"};
        bool               two    = false;
        for (const char* o : ops2)
            if (s.compare(i, 2, o) == 0)
            {
                t.push_back({Tok::Op, o});
                i += 2;
                two = true;
                break;
            }
        if (two)
            continue;
        if (std::strchr("()+-*/%<>=!,", c))
        {
            t.push_back({Tok::Op, std::string(1, c)});
            ++i;
            continue;
        }
        err = std::string("unexpected character '") + c + "'";
        return {};
    }
    t.push_back({Tok::End, ""});
    return t;
}

class Parser {
   public:
    Parser(std::vector<Tok> t) :
        toks(std::move(t)) {}

    std::unique_ptr<Expr> parse(std::string& e) {
        auto r = expr();
        if (err.empty() && peek().kind != Tok::End)
            err = "unexpected '" + peek().text + "'";
        e = err;
        return err.empty() ? std::move(r) : nullptr;
    }
    int firstFeature = -1;
    Side firstSide   = Side::Us;

   private:
    std::vector<Tok> toks;
    size_t           pos = 0;
    std::string      err;

    const Tok& peek() const { return toks[pos]; }
    bool       is(const char* op) const {
        return (peek().kind == Tok::Op || peek().kind == Tok::Ident) && peek().text == op;
    }
    bool accept(const char* op) {
        if (is(op))
        {
            ++pos;
            return true;
        }
        return false;
    }
    void expect(const char* op) {
        if (!accept(op) && err.empty())
            err = std::string("expected '") + op + "'";
    }
    static std::unique_ptr<Expr> node(Expr::Op op) {
        auto e = std::make_unique<Expr>();
        e->op  = op;
        return e;
    }
    static std::unique_ptr<Expr> bin(Expr::Op op, std::unique_ptr<Expr> a, std::unique_ptr<Expr> b) {
        auto e = node(op);
        e->kids.push_back(std::move(a));
        e->kids.push_back(std::move(b));
        return e;
    }

    std::unique_ptr<Expr> expr() {
        auto a = conj();
        while (err.empty() && (accept("or") || accept("||")))
            a = bin(Expr::Or, std::move(a), conj());
        return a;
    }
    std::unique_ptr<Expr> conj() {
        auto a = negation();
        while (err.empty() && (accept("and") || accept("&&")))
            a = bin(Expr::And, std::move(a), negation());
        return a;
    }
    std::unique_ptr<Expr> negation() {
        if (accept("not") || accept("!"))
        {
            auto e = node(Expr::Not);
            e->kids.push_back(negation());
            return e;
        }
        return comparison();
    }
    std::unique_ptr<Expr> comparison() {
        auto a = sum();
        static const std::pair<const char*, Expr::Op> ops[] = {
          {"<=", Expr::Le}, {">=", Expr::Ge}, {"==", Expr::Eq}, {"!=", Expr::Ne},
          {"<", Expr::Lt},  {">", Expr::Gt},  {"=", Expr::Eq}};
        for (auto& [t, op] : ops)
            if (accept(t))
                return bin(op, std::move(a), sum());
        return a;
    }
    std::unique_ptr<Expr> sum() {
        auto a = product();
        while (err.empty())
        {
            if (accept("+"))
                a = bin(Expr::Add, std::move(a), product());
            else if (accept("-"))
                a = bin(Expr::Sub, std::move(a), product());
            else
                break;
        }
        return a;
    }
    std::unique_ptr<Expr> product() {
        auto a = unary();
        while (err.empty())
        {
            if (accept("*"))
                a = bin(Expr::Mul, std::move(a), unary());
            else if (accept("/"))
                a = bin(Expr::Div, std::move(a), unary());
            else if (accept("%"))
                a = bin(Expr::Mod, std::move(a), unary());
            else
                break;
        }
        return a;
    }
    std::unique_ptr<Expr> unary() {
        if (accept("-"))
        {
            auto e = node(Expr::Neg);
            e->kids.push_back(unary());
            return e;
        }
        return primary();
    }
    std::unique_ptr<Expr> primary() {
        const Tok t = peek();
        if (t.kind == Tok::Num)
        {
            ++pos;
            auto e   = node(Expr::Num);
            e->value = t.num;
            return e;
        }
        if (accept("("))
        {
            auto e = expr();
            expect(")");
            return e;
        }
        if (t.kind != Tok::Ident)
        {
            if (err.empty())
                err = t.kind == Tok::End ? "unexpected end of expression"
                                         : "unexpected '" + t.text + "'";
            return node(Expr::Num);
        }
        ++pos;
        if (t.text == "true" || t.text == "false")
        {
            auto e   = node(Expr::Num);
            e->value = t.text == "true";
            return e;
        }
        static const std::pair<const char*, Expr::Op> funcs[] = {
          {"min", Expr::Min}, {"max", Expr::Max}, {"abs", Expr::Abs}, {"clamp", Expr::Clamp},
          {"if", Expr::If}};
        for (auto& [name, op] : funcs)
            if (t.text == name)
            {
                auto e = node(op);
                expect("(");
                do
                    e->kids.push_back(expr());
                while (err.empty() && accept(","));
                expect(")");
                size_t need = op == Expr::Abs ? 1 : op == Expr::Clamp || op == Expr::If ? 3 : 2;
                if (err.empty() && e->kids.size() != need)
                    err = t.text + "() takes " + std::to_string(need) + " argument(s)";
                return e;
            }
        const int id = feature_id(t.text);
        if (id < 0)
        {
            if (err.empty())
                err = "unknown feature '" + t.text + "' (the UCI command 'ontology' lists them)";
            return node(Expr::Num);
        }
        auto e   = node(Expr::Feature);
        e->value = id;
        if (accept("("))
        {
            const std::string s = peek().text;
            if (s == "us" || s == "them" || s == "white" || s == "black")
            {
                ++pos;
                e->side = s == "us"     ? Side::Us
                        : s == "them"   ? Side::Them
                        : s == "white"  ? Side::White
                                        : Side::Black;
            }
            else if (err.empty())
                err = "side expected in " + t.text + "(): us, them, white or black";
            expect(")");
        }
        if (firstFeature < 0 && features()[id].sided)
        {
            firstFeature = id;
            firstSide    = e->side;
        }
        return e;
    }
};

// Compiles an expression; 'first' receives the first sided feature it uses (or -1)
std::unique_ptr<Expr>
compile(const std::string& text, std::string& err, int* first = nullptr, Side* firstSide = nullptr) {
    std::vector<Tok> t = lex(text, err);
    if (!err.empty())
        return nullptr;
    Parser p(std::move(t));
    auto   e = p.parse(err);
    if (first)
        *first = p.firstFeature;
    if (firstSide)
        *firstSide = p.firstSide;
    return e;
}

// ================================================================================================
// Evaluation of the principles
// ================================================================================================
struct FeatureCache {
    const EvalContext& ctx;
    int                value[128][COLOR_NB];
    bool               done[128][COLOR_NB];
    explicit FeatureCache(const EvalContext& c) :
        ctx(c) {
        assert(features().size() <= 128);
        std::memset(done, 0, sizeof(done));
    }
    int get(int id, Color c) {
        if (!done[id][c])
        {
            value[id][c] = features()[id].fn(ctx, c, nullptr);
            done[id][c]  = true;
        }
        return value[id][c];
    }
};

inline Color resolve(Side s, Color us) {
    return s == Side::Us ? us : s == Side::Them ? ~us : s == Side::White ? WHITE : BLACK;
}

int eval(const Expr& e, FeatureCache& fc, Color us) {
    auto k = [&](int i) { return eval(*e.kids[i], fc, us); };
    switch (e.op)
    {
    case Expr::Num :
        return e.value;
    case Expr::Feature :
        return fc.get(e.value, resolve(e.side, us));
    case Expr::Neg :
        return -k(0);
    case Expr::Not :
        return !k(0);
    case Expr::Add :
        return k(0) + k(1);
    case Expr::Sub :
        return k(0) - k(1);
    case Expr::Mul :
        return k(0) * k(1);
    case Expr::Div : {
        int d = k(1);
        return d ? k(0) / d : 0;
    }
    case Expr::Mod : {
        int d = k(1);
        return d ? k(0) % d : 0;
    }
    case Expr::Lt :
        return k(0) < k(1);
    case Expr::Le :
        return k(0) <= k(1);
    case Expr::Gt :
        return k(0) > k(1);
    case Expr::Ge :
        return k(0) >= k(1);
    case Expr::Eq :
        return k(0) == k(1);
    case Expr::Ne :
        return k(0) != k(1);
    case Expr::And :
        return k(0) && k(1);
    case Expr::Or :
        return k(0) || k(1);
    case Expr::Min :
        return std::min(k(0), k(1));
    case Expr::Max :
        return std::max(k(0), k(1));
    case Expr::Abs :
        return std::abs(k(0));
    case Expr::Clamp :
        return std::clamp(k(0), std::min(k(1), k(2)), std::max(k(1), k(2)));
    case Expr::If :
        return k(0) ? k(1) : k(2);
    }
    return 0;
}

// ================================================================================================
// .ont files
// ================================================================================================
std::string trim(const std::string& s) {
    size_t a = s.find_first_not_of(" \t\r\n");
    size_t b = s.find_last_not_of(" \t\r\n");
    return a == std::string::npos ? "" : s.substr(a, b - a + 1);
}

// Strips a trailing comment ('#' outside quotes)
std::string strip_comment(const std::string& s) {
    bool q = false;
    for (size_t i = 0; i < s.size(); ++i)
    {
        if (s[i] == '"' && (i == 0 || s[i - 1] != '\\'))
            q = !q;
        else if (s[i] == '#' && !q)
            return s.substr(0, i);
    }
    return s;
}

// Value of a quoted (or bare) string
std::string unquote(const std::string& s) {
    std::string t = trim(s);
    if (t.size() >= 2 && t.front() == '"' && t.back() == '"')
    {
        std::string r;
        for (size_t i = 1; i + 1 < t.size(); ++i)
            if (t[i] == '\\' && i + 2 < t.size())
            {
                char n = t[++i];
                r += n == 'n' ? '\n' : n;
            }
            else
                r += t[i];
        return r;
    }
    return t;
}

std::string quote(const std::string& s) {
    std::string r = "\"";
    for (char c : s)
        r += c == '"' ? std::string("\\\"") : c == '\n' ? std::string("\\n") : std::string(1, c);
    return r + "\"";
}

// Centipawns of the trace (UCI scale) to internal units, with the WDL normalisation of the
// anchor material (58 points): the inverse of UCIEngine::to_cp() for a typical middlegame.
int cp_to_internal(int cp) {
    return int(std::lround(cp * WDLModel::win_rate_params(58).a / 100.0));
}

// Numbers of a value list: "54 34", "(54, 34)", "20cp 35cp". 'cp' converts centipawns.
bool numbers(const std::string& s, std::vector<int>& out, std::vector<bool>* cp = nullptr) {
    std::string t;
    for (char c : s)
        t += (c == ',' || c == '(' || c == ')' || c == '=') ? ' ' : c;
    std::istringstream is(t);
    std::string        w;
    while (is >> w)
    {
        bool isCp = w.size() > 2 && w.compare(w.size() - 2, 2, "cp") == 0;
        if (isCp)
            w.resize(w.size() - 2);
        char* end = nullptr;
        long  v   = std::strtol(w.c_str(), &end, 10);
        if (!end || *end)
            return false;
        out.push_back(int(v));
        if (cp)
            cp->push_back(isCp);
    }
    return !out.empty();
}

std::string dir_of(const std::string& f) {
    size_t k = f.find_last_of("/\\");
    return k == std::string::npos ? "" : f.substr(0, k + 1);
}

bool is_base_spec(const std::string& s) {
    std::string l;
    for (char c : trim(s))
        l += char(std::tolower((unsigned char) c));
    return l.empty() || l == "base" || l == "<base>" || l == "<empty>" || l == "none";
}

struct Loader {
    School&               s;
    std::set<std::string> visiting;
    bool                  ok = true;

    void warn(const std::string& file, int line, const std::string& msg) {
        info(file + ":" + std::to_string(line) + ": " + msg);
    }

    bool apply_param(const std::string& file, int line, const std::string& lhs, const std::string& rhs) {
        std::string name = trim(lhs), idx;
        size_t      b    = name.find('[');
        if (b != std::string::npos)
        {
            size_t e = name.find(']', b);
            if (e == std::string::npos)
                return warn(file, line, "missing ']'"), false;
            idx  = trim(name.substr(b + 1, e - b - 1));
            name = trim(name.substr(0, b));
        }
        const Parameter* p = parameter(name);
        if (!p)
            return warn(file, line, "unknown parameter '" + name + "'"), false;
        std::vector<int> v;
        if (!numbers(rhs, v))
            return warn(file, line, "bad value list '" + trim(rhs) + "'"), false;
        const int per = p->kind == ParamKind::Score ? 2 : 1;
        int       first = 0, count = p->size;
        if (!idx.empty())
        {
            if ((first = p->index_of(idx)) < 0)
                return warn(file, line, "unknown index '" + idx + "' of " + name), false;
            count = 1;
        }
        if (per == 2 && count == 1 && v.size() == 1)
            v.push_back(v[0]);  // "param X[i] = 30" sets MG and EG
        if (int(v.size()) != count * per)
            return warn(file, line,
                        name + " needs " + std::to_string(count * per) + " value(s), got "
                          + std::to_string(v.size())),
                   false;
        for (int i = 0; i < count; ++i)
        {
            int mg = v[i * per], eg = per == 2 ? v[i * per + 1] : 0;
            p->set(first + i, mg, eg);
            s.paramSets.push_back({name, first + i, mg, eg});
        }
        return true;
    }

    bool apply_weight(const std::string& file, int line, const std::string& lhs, const std::string& rhs) {
        Concept* c = s.find_concept(trim(lhs));
        if (!c)
            return warn(file, line, "unknown concept '" + trim(lhs) + "'"), false;
        std::vector<int> v;
        if (!numbers(rhs, v) || v.size() > 2)
            return warn(file, line, "weight needs 'mg [eg]' in percent"), false;
        c->weight[0] = std::clamp(v[0], 0, 400);
        c->weight[1] = std::clamp(v.size() > 1 ? v[1] : v[0], 0, 400);
        return true;
    }

    // "key value" / "key = value"
    static void split(const std::string& line, std::string& key, std::string& rest) {
        size_t k = line.find_first_of(" \t=");
        key      = line.substr(0, k);
        rest     = k == std::string::npos ? "" : trim(line.substr(k));
        if (!rest.empty() && rest[0] == '=')
            rest = trim(rest.substr(1));
    }

    bool load(const std::string& file, const std::string& from, int depth) {
        if (depth > 16)
            return info("'extends' chain too deep at " + file), false;
        std::string path = file;
        std::ifstream in(path);
        if (!in && !from.empty())
        {
            path = dir_of(from) + file;
            in.open(path);
        }
        if (!in)
            return info("unable to open " + file), false;
        if (!visiting.insert(path).second)
            return info("'extends' cycle at " + path), false;

        std::vector<std::string> lines;
        for (std::string l; std::getline(in, l);)
            lines.push_back(l);

        // Pass 1: 'extends' first, whatever its place in the file
        for (size_t i = 0; i < lines.size(); ++i)
        {
            std::string key, rest;
            split(trim(strip_comment(lines[i])), key, rest);
            if (key == "extends")
            {
                std::string parent = unquote(rest);
                if (!is_base_spec(parent) && !load(parent, path, depth + 1))
                    return false;
            }
        }
        s.chain.push_back(path);

        // Pass 2: the directives, in order
        enum {
            TOP,
            CONCEPT,
            PRINCIPLE
        } mode = TOP;
        Concept*                   cur  = nullptr;
        std::unique_ptr<Principle> pr;
        std::vector<std::string>   whens;
        int                        blockLine = 0;

        auto finish_principle = [&]() {
            if (!pr)
                return;
            std::string err;
            if (!whens.empty())
            {
                std::string t;
                for (auto& w : whens)
                    t += (t.empty() ? "(" : " and (") + w + ")";
                pr->whenText = whens.size() == 1 ? whens[0] : t;
                int  ff = -1;
                Side fs = Side::Us;
                pr->when = compile(pr->whenText, err, &ff, &fs);
                if (pr->whereFeature < 0 && ff >= 0)
                {
                    pr->whereFeature = ff;
                    pr->whereSide    = fs;
                }
                if (err.size())
                    return warn(file, blockLine, "principle " + pr->id + ", when: " + err),
                           pr.reset();
            }
            if (!pr->scaleText.empty())
            {
                int  ff = -1;
                Side fs = Side::Us;
                if (!(pr->scale = compile(pr->scaleText, err, &ff, &fs)))
                    return warn(file, blockLine, "principle " + pr->id + ", scale: " + err),
                           pr.reset();
                if (pr->whereFeature < 0 && ff >= 0)  // {where}: 'when' first, then 'scale'
                {
                    pr->whereFeature = ff;
                    pr->whereSide    = fs;
                }
            }
            if (!s.find_concept(pr->conceptId))
                return warn(file, blockLine,
                            "principle " + pr->id + ": unknown concept '" + pr->conceptId + "'"),
                       pr.reset();
            pr->file = path;
            auto it  = std::find_if(s.principles.begin(), s.principles.end(),
                                    [&](auto& q) { return q->id == pr->id; });
            if (it != s.principles.end())
                *it = std::move(pr);  // a school redefines a principle of its parent
            else
                s.principles.push_back(std::move(pr));
        };

        for (size_t i = 0; i < lines.size(); ++i)
        {
            const int   ln = int(i) + 1;
            std::string line = trim(strip_comment(lines[i]));
            while (!line.empty() && line.back() == '\\' && i + 1 < lines.size())
                line = trim(line.substr(0, line.size() - 1)) + " " + trim(strip_comment(lines[++i]));
            if (line.empty())
                continue;
            std::string key, rest;
            split(line, key, rest);

            if (key == "end")
            {
                if (mode == PRINCIPLE)
                    finish_principle();
                mode = TOP;
                cur  = nullptr;
                continue;
            }

            if (mode == CONCEPT)
            {
                if (key == "name")
                    cur->name = unquote(rest);
                else if (key == "doc")
                    cur->doc = unquote(rest);
                else if (key == "say")
                    cur->say = unquote(rest);
                else if (key == "weight")
                    apply_weight(file, ln, cur->id, rest);
                else if (key == "parent")
                {
                    if (cur->builtin)
                        warn(file, ln, "the parent of a base concept cannot change");
                    else if (!s.find_concept(rest))
                        warn(file, ln, "unknown parent concept '" + rest + "'");
                    else
                        cur->parent = rest;
                }
                else
                    warn(file, ln, "unknown concept attribute '" + key + "'");
                continue;
            }

            if (mode == PRINCIPLE)
            {
                if (key == "name")
                    pr->name = unquote(rest);
                else if (key == "concept")
                    pr->conceptId = rest;
                else if (key == "when")
                    whens.push_back(rest);
                else if (key == "scale")
                    pr->scaleText = rest;
                else if (key == "where")
                {
                    std::string f = rest, sd;
                    size_t      b = f.find('(');
                    if (b != std::string::npos)
                    {
                        sd = trim(f.substr(b + 1, f.find(')') - b - 1));
                        f  = trim(f.substr(0, b));
                    }
                    pr->whereText    = rest;
                    pr->whereFeature = feature_id(f);
                    pr->whereSide    = sd == "them" ? Side::Them : Side::Us;
                    if (pr->whereFeature < 0)
                        warn(file, ln, "unknown feature '" + f + "' in where");
                }
                else if (key == "score")
                {
                    std::vector<int>  v;
                    std::vector<bool> cp;
                    if (!numbers(rest, v, &cp) || v.size() > 2)
                        warn(file, ln, "score needs 'mg [eg]' (internal units, or with 'cp')");
                    else
                    {
                        if (v.size() == 1)
                            v.push_back(v[0]), cp.push_back(cp[0]);
                        pr->mg = cp[0] ? cp_to_internal(v[0]) : v[0];
                        pr->eg = cp[1] ? cp_to_internal(v[1]) : v[1];
                    }
                }
                else if (key == "say")
                    pr->say = unquote(rest);
                else if (key == "source")
                    pr->source = unquote(rest);
                else
                    warn(file, ln, "unknown principle attribute '" + key + "'");
                continue;
            }

            // Top level
            if (key == "extends")
                continue;  // done in pass 1
            else if (key == "school")
                s.name = unquote(rest);
            else if (key == "author")
                s.author = unquote(rest);
            else if (key == "description")
                s.description = unquote(rest);
            else if (key == "verbal_threshold")
                s.verbalThreshold = std::atoi(rest.c_str());
            else if (key == "weight" || key == "param")
            {
                size_t eq = rest.find('=');
                if (eq == std::string::npos)
                    warn(file, ln, key + " needs '<name> = <values>'");
                else if (key == "weight")
                    apply_weight(file, ln, rest.substr(0, eq), rest.substr(eq + 1));
                else
                    apply_param(file, ln, rest.substr(0, eq), rest.substr(eq + 1));
            }
            else if (key == "disable")
            {
                auto it = std::remove_if(s.principles.begin(), s.principles.end(),
                                         [&](auto& q) { return q->id == rest; });
                if (it == s.principles.end())
                    warn(file, ln, "disable: no principle '" + rest + "'");
                s.principles.erase(it, s.principles.end());
            }
            else if (key == "concept")
            {
                std::string id = rest, parent;
                size_t      k  = rest.find(" parent ");
                if (k != std::string::npos)
                {
                    id     = trim(rest.substr(0, k));
                    parent = trim(rest.substr(k + 8));
                }
                mode = CONCEPT;
                if (!(cur = s.find_concept(id)))
                {
                    if (parent.empty())
                        parent = "School";
                    if (!s.find_concept(parent))
                    {
                        warn(file, ln, "unknown parent concept '" + parent + "'");
                        parent = "School";
                    }
                    Concept c = make_concept(id.c_str(), parent.c_str(), id.c_str(), -1, -1, "", "");
                    c.builtin = false;
                    s.concepts.push_back(c);
                    cur = &s.concepts.back();
                }
                else if (!parent.empty() && parent != cur->parent)
                    warn(file, ln, "concept " + id + " already exists: parent ignored");
            }
            else if (key == "principle")
            {
                mode = PRINCIPLE;
                pr   = std::make_unique<Principle>();
                pr->id      = rest;
                pr->name    = rest;
                pr->conceptId = "School";
                whens.clear();
                blockLine = ln;
                if (rest.empty())
                    warn(file, ln, "principle without id");
            }
            else
                warn(file, ln, "unknown directive '" + key + "'");
        }
        if (mode != TOP)
            warn(file, int(lines.size()), "missing 'end'");
        visiting.erase(path);
        return true;
    }
};

// Weight of a concept path (the concept and its ancestors), percent. 'skip': a concept whose
// weight is applied elsewhere (the School concept is the weight of the whole School term).
void path_weight(const School& s, const std::string& id, int w[2], const char* skip = nullptr) {
    w[0] = w[1] = 100;
    for (const Concept* c = s.find_concept(id); c;
         c = c->parent.empty() ? nullptr : s.find_concept(c->parent))
        if (!skip || c->id != skip)
            for (int p = 0; p < 2; ++p)
                w[p] = w[p] * c->weight[p] / 100;
}

void install(School* s) {
    // Concept weights of the terms of the detailed part
    for (int i = 0; i < AVATAR_NB; ++i)
        ConceptWeights[i][MG] = ConceptWeights[i][EG] = 100;
    for (const auto& c : s->concepts)
        if (c.weightIndex >= 0)
        {
            int w[2];
            path_weight(*s, c.id, w);
            ConceptWeights[c.weightIndex][MG] = w[0];
            ConceptWeights[c.weightIndex][EG] = w[1];
        }
    for (auto& p : s->principles)
    {
        // the weight of the School concept is applied to the whole term (SCHOOL_INDEX), the
        // weights of the other concepts of its path (e.g. Pieces > Rooks) to the principle
        int w[2];
        path_weight(*s, p->conceptId, w, "School");
        p->wmg = w[0];
        p->weg = w[1];
    }
    s->isBase = s->principles.empty() && s->paramSets.empty() && s->chain.empty();
    Active.store(s, std::memory_order_release);
}

const char* side_name(Color c) { return c == WHITE ? "White" : "Black"; }

std::string replace_all(std::string s, const std::string& a, const std::string& b) {
    for (size_t k = 0; (k = s.find(a, k)) != std::string::npos; k += b.size())
        s.replace(k, a.size(), b);
    return s;
}

std::string squares(Bitboard b) {
    std::string r;
    while (b)
        r += (r.empty() ? "" : ", ") + UCIEngine::square(pop_lsb(b));
    return r;
}

}  // namespace

// ================================================================================================
// Parameter
// ================================================================================================
int Parameter::index_of(const std::string& label) const {
    for (size_t i = 0; i < labels.size(); ++i)
        if (labels[i] == label)
            return int(i);
    char* end = nullptr;
    long  v   = std::strtol(label.c_str(), &end, 10);
    return (end && !*end && !label.empty() && v >= 0 && v < size) ? int(v) : -1;
}

void Parameter::get(int i, int& mg, int& eg) const {
    if (kind == ParamKind::Score)
    {
        ScoreForClassical s = static_cast<ScoreForClassical*>(data)[i];
        mg                  = mg_value(s);
        eg                  = eg_value(s);
    }
    else
    {
        mg = static_cast<int*>(data)[i];
        eg = 0;
    }
}

void Parameter::set(int i, int mg, int eg) const {
    if (kind == ParamKind::Score)
        static_cast<ScoreForClassical*>(data)[i] = make_score(mg, eg);
    else
        static_cast<int*>(data)[i] = mg;
}

void Parameter::reset() const {
    for (int i = 0; i < size; ++i)
        kind == ParamKind::Score ? set(i, base[2 * i], base[2 * i + 1]) : set(i, base[i], 0);
}

bool Parameter::changed() const {
    for (int i = 0; i < size; ++i)
    {
        int mg, eg;
        get(i, mg, eg);
        if (kind == ParamKind::Score ? (mg != base[2 * i] || eg != base[2 * i + 1]) : mg != base[i])
            return true;
    }
    return false;
}

void add_parameter(Parameter p) {
    p.base.clear();
    for (int i = 0; i < p.size; ++i)
    {
        int mg, eg;
        p.get(i, mg, eg);
        p.base.push_back(mg);
        if (p.kind == ParamKind::Score)
            p.base.push_back(eg);
    }
    Params.push_back(std::move(p));
}

const std::vector<Parameter>& parameters() { return Params; }

const Parameter* parameter(const std::string& name) {
    for (const auto& p : Params)
        if (p.name == name)
            return &p;
    return nullptr;
}

// ================================================================================================
// School
// ================================================================================================
const Concept* School::find_concept(const std::string& id) const {
    for (const auto& c : concepts)
        if (c.id == id)
            return &c;
    return nullptr;
}
Concept* School::find_concept(const std::string& id) {
    for (auto& c : concepts)
        if (c.id == id)
            return &c;
    return nullptr;
}

void init() {
    if (Params.empty())
        Eval::register_parameters();
    build_base_concepts(BaseSchool);
    install(&BaseSchool);
}

const School& active() { return *Active.load(std::memory_order_acquire); }

bool has_principles() { return !Active.load(std::memory_order_relaxed)->principles.empty(); }

void load_school(const std::string& spec) {
    for (const auto& p : Params)
        p.reset();
    if (is_base_spec(spec))
    {
        install(&BaseSchool);
        info("base ontology active");
        return;
    }
    auto s = std::make_unique<School>();
    build_base_concepts(*s);
    s->name = "";
    Loader ld{*s, {}, true};
    if (!ld.load(trim(spec), "", 0))
    {
        for (const auto& p : Params)
            p.reset();
        install(&BaseSchool);
        info("school not loaded, base ontology active");
        return;
    }
    if (s->name.empty())
        s->name = s->chain.back();
    install(s.get());
    info("'" + s->name + "' loaded (" + std::to_string(s->principles.size()) + " principles, "
         + std::to_string(s->paramSets.size()) + " parameter values, "
         + std::to_string(s->chain.size()) + " file(s))");
    Schools.push_back(std::move(s));
}

void evaluate_principles(const EvalContext& ctx, ScoreForClassical out[COLOR_NB], bool log) {
    const School& s = active();
    FeatureCache  fc(ctx);
    for (Color c : {WHITE, BLACK})
    {
        int mg = 0, eg = 0;
        for (const auto& up : s.principles)
        {
            const Principle& p = *up;
            if (p.when && !eval(*p.when, fc, c))
                continue;
            const int k = p.scale ? eval(*p.scale, fc, c) : 1;
            if (!k)
                continue;
            const int pmg = p.mg * k * p.wmg / 100, peg = p.eg * k * p.weg / 100;
            mg += pmg;
            eg += peg;
            if (log)
            {
                Bitboard w = 0;
                if (p.whereFeature >= 0)
                    features()[p.whereFeature].fn(ctx, resolve(p.whereSide, c), &w);
                traceLog.push_back({&p, c, pmg, peg, k, w});
            }
        }
        out[c] = make_score(mg, eg);
    }
}

// ================================================================================================
// Export in .ont syntax
// ================================================================================================
void dump(std::ostream& os) {
    const School& s = active();
    os << "# Alexander chess school ontology (.ont)\n"
       << "# " << (s.isBase ? "BASE ontology: the generic part of the classical evaluation."
                            : "Active school, with all the concepts it inherits.")
       << "\n# Format: doc/ChessSchoolOntology.md\n\n"
       << "school " << quote(s.isBase ? "Base" : s.name) << "\n";
    if (!s.author.empty())
        os << "author " << quote(s.author) << "\n";
    if (!s.description.empty())
        os << "description " << quote(s.description) << "\n";
    for (size_t i = 0; i < s.chain.size(); ++i)
        os << "# layer " << i + 1 << ": " << s.chain[i] << "\n";
    os << "verbal_threshold " << s.verbalThreshold << "\n\n";

    // Concepts in tree order
    std::function<void(const std::string&, int)> walk = [&](const std::string& id, int depth) {
        const Concept* c = s.find_concept(id);
        os << "# " << std::string(depth * 2, ' ') << (depth ? "+- " : "") << c->id << "\n";
        os << "concept " << c->id;
        if (!c->parent.empty())
            os << " parent " << c->parent;
        os << "\n  name " << quote(c->name) << "\n";
        if (!c->doc.empty())
            os << "  doc " << quote(c->doc) << "\n";
        if (!c->say.empty())
            os << "  say " << quote(c->say) << "\n";
        os << "  weight " << c->weight[0] << " " << c->weight[1] << "\n";
        os << "end\n";
        for (const auto& pn : c->params)
        {
            const Parameter* p = parameter(pn);
            if (!p->doc.empty())
                os << "# " << p->name << ": " << p->doc
                   << (p->kind == ParamKind::Score ? " (mg eg)" : "") << "\n";
            for (int i = 0; i < p->size; ++i)
            {
                int mg, eg;
                p->get(i, mg, eg);
                os << "param " << p->name;
                if (p->size > 1)
                    os << "[" << (i < int(p->labels.size()) ? p->labels[i] : std::to_string(i)) << "]";
                os << " = " << mg;
                if (p->kind == ParamKind::Score)
                    os << " " << eg;
                bool changed = p->kind == ParamKind::Score
                               ? (mg != p->base[2 * i] || eg != p->base[2 * i + 1])
                               : mg != p->base[i];
                if (changed)
                    os << "   # base " << p->base[p->kind == ParamKind::Score ? 2 * i : i]
                       << (p->kind == ParamKind::Score ? " " + std::to_string(p->base[2 * i + 1]) : "");
                os << "\n";
            }
        }
        os << "\n";
        for (const auto& k : s.concepts)
            if (k.parent == id)
                walk(k.id, depth + 1);
    };
    walk("Evaluation", 0);

    os << "# ---- Principles ----\n";
    if (s.principles.empty())
        os << "# (the base ontology has no principles: they are added by the schools)\n";
    for (const auto& p : s.principles)
    {
        os << "principle " << p->id << "\n  name " << quote(p->name) << "\n  concept " << p->conceptId
           << "\n";
        if (!p->whenText.empty())
            os << "  when " << p->whenText << "\n";
        if (!p->scaleText.empty())
            os << "  scale " << p->scaleText << "\n";
        if (!p->whereText.empty())
            os << "  where " << p->whereText << "\n";
        os << "  score " << p->mg << " " << p->eg << "\n";
        if (!p->say.empty())
            os << "  say " << quote(p->say) << "\n";
        if (!p->source.empty())
            os << "  source " << quote(p->source) << "\n";
        os << "end\n\n";
    }

    os << "# ---- Feature vocabulary (words usable in 'when', 'scale', 'where') ----\n"
       << "# side argument: us (default), them, white, black. Operators: + - * / % < <= > >= ==\n"
       << "# != and or not, min(a,b) max(a,b) abs(a) clamp(x,lo,hi) if(c,a,b)\n";
    for (const auto& f : features())
        os << "#   " << std::left << std::setw(31)
           << (std::string(f.name) + (f.sided ? "(side)" : "")) << f.doc << "\n";
}

// ================================================================================================
// Verbal form (trace)
// ================================================================================================
std::string verbalize(const Position& pos, int phase) {
    const School& s = active();
    if (s.isBase)
        return "";
    std::stringstream ss;
    auto cp   = [&](int mg, int eg) {
        return UCIEngine::to_cp(Trace::Helpers::interpolate(make_score(mg, eg), phase), pos);
    };
    const Color us = pos.side_to_move();

    ss << "================================================================\n"
       << ">>> THE SCHOOL'S VIEW: " << s.name << " <<<\n";
    if (!s.author.empty())
        ss << "Formalised by " << s.author << ".\n";
    if (!s.description.empty())
        ss << s.description << "\n";
    ss << "Static analysis (depth 0) of the position as this school sees it.\n\n";

    // Emphasis
    std::vector<std::string> emph;
    for (const auto& c : s.concepts)
        if (c.builtin && (c.weight[0] != 100 || c.weight[1] != 100))
            emph.push_back(c.name + " " + std::to_string(c.weight[0]) + "%/"
                           + std::to_string(c.weight[1]) + "%");
    if (!emph.empty())
    {
        ss << "EMPHASIS (weight of the concepts, middlegame/endgame):\n  ";
        for (size_t i = 0; i < emph.size(); ++i)
            ss << (i ? ", " : "") << emph[i];
        ss << ".\n\n";
    }

    // Reading of the base concepts in the words of the school
    struct Line {
        int         cp;
        std::string text;
    };
    std::vector<Line> reading;
    for (const auto& c : s.concepts)
    {
        if (c.term < 0 || c.say.empty() || c.term == Trace::SCHOOL)
            continue;
        ScoreForClassical net = Trace::scores[c.term][WHITE] - Trace::scores[c.term][BLACK];
        int v = UCIEngine::to_cp(Trace::Helpers::interpolate(net, phase), pos);
        if (std::abs(v) < s.verbalThreshold)
            continue;
        const Color lead = v > 0 ? WHITE : BLACK;
        std::string t    = c.say;
        t = replace_all(t, "{Leader}", side_name(lead));
        t = replace_all(t, "{Trailer}", side_name(~lead));
        t = replace_all(t, "{leader}", side_name(lead));
        t = replace_all(t, "{trailer}", side_name(~lead));
        t = replace_all(t, "{value}", std::to_string(std::abs(v)));
        t = replace_all(t, "{name}", c.name);
        reading.push_back({std::abs(v), t});
    }
    std::stable_sort(reading.begin(), reading.end(),
                     [](const Line& a, const Line& b) { return a.cp > b.cp; });
    ss << "HOW THE SCHOOL READS THE POSITION:\n";
    if (reading.empty())
        ss << "  No factor stands out: the position is balanced in every respect.\n";
    for (const auto& l : reading)
        ss << "  - " << l.text << "\n";
    ss << "\n";

    // Principles that apply
    std::vector<const Firing*> fired;
    for (const auto& f : traceLog)
        fired.push_back(&f);
    std::stable_sort(fired.begin(), fired.end(), [&](const Firing* a, const Firing* b) {
        return std::abs(cp(a->mg, a->eg)) > std::abs(cp(b->mg, b->eg));
    });
    ss << "PRINCIPLES OF THE SCHOOL THAT APPLY:\n";
    if (fired.empty())
        ss << "  None of the " << s.principles.size() << " principles applies here.\n";
    int total[COLOR_NB] = {0, 0};
    for (const Firing* f : fired)
    {
        const int   v = cp(f->mg, f->eg);
        std::string t = f->p->say.empty() ? f->p->name : f->p->say;
        t = replace_all(t, "{Side}", side_name(f->c));
        t = replace_all(t, "{side}", side_name(f->c));
        t = replace_all(t, "{Them}", side_name(~f->c));
        t = replace_all(t, "{them}", side_name(~f->c));
        t = replace_all(t, "{value}", std::to_string(v));
        t = replace_all(t, "{scale}", std::to_string(f->scale));
        t = replace_all(t, "{where}", f->where ? squares(f->where) : std::string("-"));
        t = replace_all(t, "{name}", f->p->name);
        total[f->c] += v;
        ss << "  - " << (f->c == us ? "You" : side_name(f->c)) << " " << std::showpos << v
           << std::noshowpos << " cp  [" << f->p->id << "] " << t << "\n";
        if (!f->p->source.empty())
            ss << "      (" << f->p->source << ")\n";
    }
    const int net = total[us] - total[~us];
    ss << "\nIN THE SCHOOL'S WORDS: "
       << (fired.empty()    ? "its principles are silent here: the base evaluation decides."
           : std::abs(net) < 10 ? "its principles balance each other out."
           : net > 0        ? std::string("its principles favour you (") + side_name(us) + "), "
                               + std::to_string(net) + " cp."
                            : std::string("its principles favour ") + side_name(~us) + ", "
                                + std::to_string(-net) + " cp.")
       << "\n================================================================\n";
    return ss.str();
}

std::string technical(const Position& pos, int phase) {
    const School&     s = active();
    std::stringstream ss;
    ss << "\n=== CHESS SCHOOL: " << (s.isBase ? std::string("Base (no principles)") : s.name)
       << " ===\n";
    if (s.isBase)
        return ss.str() + "  The base ontology is active: the evaluation is the original one.\n";
    for (size_t i = 0; i < s.chain.size(); ++i)
        ss << "  layer " << i + 1 << ": " << s.chain[i] << "\n";
    int changed = 0;
    for (const auto& p : Params)
        changed += p.changed();
    ss << "  principles: " << s.principles.size() << ", parameters changed: " << changed << "\n";
    ss << "   +-----------+----------------------+-------+-------------+-------+-------+\n"
       << "   | Principle | Concept              | Side  |  MG    EG   | Total | Scale |\n"
       << "   +-----------+----------------------+-------+-------------+-------+-------+\n";
    for (const auto& f : traceLog)
    {
        ss << "   | " << std::left << std::setw(9) << f.p->id.substr(0, 9) << " | " << std::setw(20)
           << f.p->conceptId.substr(0, 20) << " | " << std::setw(5) << side_name(f.c) << std::right
           << " | " << std::setw(5) << UCIEngine::to_cp(f.mg, pos) << " " << std::setw(5)
           << UCIEngine::to_cp(f.eg, pos) << " | " << std::setw(5)
           << UCIEngine::to_cp(Trace::Helpers::interpolate(make_score(f.mg, f.eg), phase), pos)
           << " | " << std::setw(5) << f.scale << " |";
        if (f.where)
            ss << " " << squares(f.where);
        ss << "\n";
    }
    ss << "   +-----------+----------------------+-------+-------------+-------+-------+\n";
    return ss.str();
}

}  // namespace Ontology

}  // namespace Alexander
