/*
  Alexander, a UCI chess playing engine derived from Stockfish
  Copyright (C) 2004-2026 Alexander developers (see AUTHORS file)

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

#include <iostream>
#include <memory>
#include <utility>

#include "attacks.h"
#include "bitboard.h"
//for classical begin
#include "evaluate.h"
#include "endgame.h"
#include "psqt.h"
//for classical end
#include "misc.h"
#include "position.h"
#include "tune.h"
// wdl model
#include "uci.h"
#include "wdl/win_probability.h"
#include "ontology/ontology.h"  // [SC:ontology]
#include "learn/learn.h"  // learning

using namespace Alexander;

#ifdef UNIVERSAL_BINARY
namespace Alexander {

int main(int argc, char* argv[]);  // silence 'no previous declaration'

__attribute__((used))  // keep main alive
#endif

int main(int argc, char* argv[]) {

    std::cout << engine_info() << std::endl;

    WDLModel::init();  // wdl model

    Attacks::init();
    Position::init();

    auto cli = CommandLine(argc, argv);
    auto uci = std::make_unique<UCIEngine>(std::move(cli));
    LD.init(uci->engine_options());  // learning

    Tune::init(uci->engine_options());
    //for classical begin
    Eval::initHandicapMode(uci->engine_options());
    Eval::loadAvatar(uci->engine_options()["Avatar File"]);  //handicap mode
    Ontology::init();                                         // [SC:ontology] base ontology
    if (std::string(uci->engine_options()["Chess School"]) != "base")
        Ontology::load_school(uci->engine_options()["Chess School"]);
    PSQT::init();
    Bitbases::init();
    Endgames::init();
    //for classical end

    uci->loop();

    return 0;
}

#ifdef UNIVERSAL_BINARY
}  // namespace Alexander

    #ifdef UNIVERSAL_NEEDS_MAIN_SHIM
int main(int argc, char* argv[]) { return Alexander::main(argc, argv); }
    #endif
#endif
