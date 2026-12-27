#!/usr/bin/env bash
# ==================================================
# ALEXANDER AVATAR ANALYZER - ULTIMATE EDITION
# Versione Linux di run.bat: stesso menu, stessi prompt, stessi default,
# stesse righe di comando. Differenze dovute al sistema:
#   - percorsi con "/" e motori senza ".exe";
#   - si parte sempre dalla cartella dello script;
#   - "~/" nei percorsi digitati viene espanso (Python non lo farebbe);
#   - un motore presente ma non eseguibile viene segnalato (chmod +x).
# Uso:  chmod +x run.sh   (una volta)   poi   ./run.sh
# ==================================================

cd "$(dirname "${BASH_SOURCE[0]}")" || exit 1

# Force Python to write immediately to stdout
export PYTHONUNBUFFERED=1
# Equivalente di "chcp 65001": l'output (con emoji) non deve dipendere dalla lingua del terminale
export PYTHONIOENCODING="${PYTHONIOENCODING:-utf-8}"

echo "=================================================="
echo "ALEXANDER AVATAR ANALYZER - ULTIMATE EDITION"
echo "=================================================="
echo

# --- CONFIGURAZIONE BASE ---
# Interprete, in ordine: PYTHON_BIN se impostato (PYTHON_BIN=/percorso/python ./run.sh);
# l'ambiente virtuale attivo; ./venv se esiste (quello del README); python3 di sistema.
if [ -z "${PYTHON_BIN:-}" ]; then
    if [ -z "${VIRTUAL_ENV:-}${CONDA_PREFIX:-}" ] && [ -x "venv/bin/python" ]; then
        PYTHON_BIN="venv/bin/python"
    elif command -v python3 >/dev/null 2>&1; then
        PYTHON_BIN="python3"
    else
        PYTHON_BIN="python"
    fi
fi
EXE_CMD=("$PYTHON_BIN" main.py)
# Se esiste l'eseguibile compilato, usalo (togli il commento sotto se serve)
# EXE_CMD=(dist/AlexanderAvatarAnalyzer)

if ! command -v "${EXE_CMD[0]}" >/dev/null 2>&1; then
    echo "[ERROR] '${EXE_CMD[0]}' not found. Install Python 3 or activate the virtual environment (source venv/bin/activate)."
    exit 1
fi

PGN_FILE="analysis_data/all.pgn"
TRAITS_PTR="analysis_data/traits.ptr"
OUTPUT_DIR="output"

# Motori ed Eseguibili
ENGINE_ALEXANDER="chess_engines/alexander"
ENGINE_SHASHCHESS="chess_engines/shashchess"
HASHKEY_GENERATOR="chess_engines/hashkeygenerator"

# --- CONTROLLI AMBIENTALI ---
mkdir -p analysis_data chess_engines output

# --- FUNZIONI DI SERVIZIO ---

# ask VARIABILE "prompt": legge una riga (con editing e Tab sui percorsi se c'e' un terminale).
# Restituisce 1 se l'input e' finito.
ask() {
    local __reply="" __status=0
    if [ -t 0 ]; then
        read -e -r -p "$2" __reply || __status=1
    else
        printf '%s' "$2"
        read -r __reply || __status=1
        printf '\n'
    fi
    __reply="${__reply%$'\r'}"
    printf -v "$1" '%s' "$__reply"
    return $__status
}

# trim "testo": toglie gli spazi in testa e in coda
trim() {
    local value="$1"
    value="${value#"${value%%[![:space:]]*}"}"
    value="${value%"${value##*[![:space:]]}"}"
    printf '%s' "$value"
}

# clean_path "percorso": toglie le virgolette (anche gli apici del trascinamento nel terminale)
# ed espande "~/" iniziale.
clean_path() {
    local value
    value="$(trim "$1")"
    value="${value//\"/}"
    if [ "${#value}" -ge 2 ] && [ "${value:0:1}" = "'" ] && [ "${value: -1}" = "'" ]; then
        value="${value:1:${#value}-2}"
    fi
    # shellcheck disable=SC2088  # qui la tilde e' il carattere digitato, da confrontare alla lettera
    case "$value" in
        "~") value="$HOME" ;;
        "~/"*) value="$HOME/${value#\~/}" ;;
    esac
    printf '%s' "$value"
}

# first_file modello...: il primo file esistente fra quelli che corrispondono ai modelli
first_file() {
    local candidate
    for candidate in "$@"; do
        if [ -f "$candidate" ]; then
            printf '%s' "$candidate"
            return 0
        fi
    done
    return 1
}

# latest_file modello...: il file modificato piu' di recente fra quelli che corrispondono
latest_file() {
    local candidate latest=""
    for candidate in "$@"; do
        [ -f "$candidate" ] || continue
        if [ -z "$latest" ] || [ "$candidate" -nt "$latest" ]; then
            latest="$candidate"
        fi
    done
    [ -n "$latest" ] && printf '%s' "$latest"
}

# check_executable "percorso": avvisa se il file c'e' ma non ha il permesso di esecuzione
check_executable() {
    if [ -f "$1" ] && [ ! -x "$1" ]; then
        echo "[WARN] $1 is not executable. Run: chmod +x \"$1\""
    fi
}

# clean_name "Nome": come CLEAN_NAME di run.bat (spazi, punti e virgole diventano "_")
clean_name() {
    local value="$1"
    value="${value// /_}"
    value="${value//./_}"
    value="${value//,/_}"
    printf '%s' "$value"
}

# finish CODICE: messaggio finale e uscita con il codice del programma
finish() {
    echo
    if [ "$1" -eq 0 ]; then
        echo "[OK] OPERATION COMPLETED SUCCESSFULLY."
    else
        echo "[ERROR] Something went wrong. Exit Code: $1"
    fi
    exit "$1"
}

# select_standard_pgn: PGN di default; se manca, il primo di analysis_data; se non c'e', lo chiede
select_standard_pgn() {
    local found
    if [ ! -f "$PGN_FILE" ]; then
        if found="$(first_file analysis_data/*.pgn analysis_data/*.PGN)"; then
            PGN_FILE="$found"
        else
            echo "[ERROR] No PGN found in analysis_data!"
            ask PGN_FILE "Enter manual path: "
            PGN_FILE="$(clean_path "$PGN_FILE")"
        fi
    fi
}

# choose_database "TITOLO" "DEFAULT" file...: elenco numerato dei database tra cui scegliere.
# Si risponde con un numero oppure con il percorso di un altro PGN. Risultato in PGN_FILE.
choose_database() {
    local title="$1" default="$2" answer index candidate default_index=""
    shift 2
    local -a list=()
    for candidate in "$@"; do
        [ -f "$candidate" ] && list+=("$candidate")
    done
    echo
    echo "--- $title ---"
    if [ "${#list[@]}" -eq 0 ]; then
        echo "[WARN] No PGN database found."
        ask PGN_FILE "Enter the PGN path: "
        PGN_FILE="$(clean_path "$PGN_FILE")"
        return
    fi
    index=0
    for candidate in "${list[@]}"; do
        index=$((index + 1))
        [ "$candidate" = "$default" ] && default_index="$index"
        echo "  [$index] $candidate"
    done
    [ -z "$default_index" ] && default_index=1
    ask answer "Select the database: number, or path of another PGN [Default: $default_index]: "
    answer="$(trim "$answer")"
    [ -z "$answer" ] && answer="$default_index"
    case "$answer" in
        *[!0-9]*)
            PGN_FILE="$(clean_path "$answer")" ;;
        *)
            if [ "$answer" -ge 1 ] && [ "$answer" -le "${#list[@]}" ]; then
                PGN_FILE="${list[$((answer - 1))]}"
            else
                PGN_FILE="${list[$((default_index - 1))]}"
            fi ;;
    esac
    echo "Database: \"$PGN_FILE\""
}

# select_interactive_pgn: propone il primo PGN di analysis_data e lascia scegliere
select_interactive_pgn() {
    local default_pgn pgn_in
    default_pgn="$(first_file analysis_data/*.pgn analysis_data/*.PGN)" || default_pgn="analysis_data/all.pgn"
    ask pgn_in "Input PGN [Default: $default_pgn]: "
    if [ -z "$pgn_in" ]; then
        PGN_FILE="$default_pgn"
    else
        PGN_FILE="$(clean_path "$pgn_in")"
    fi
}

# =========================================================
# [13] SETUP FLUSSO M (PLAYER DATABASE UPDATE)
# =========================================================
# Il database del giocatore conserva le partite annotate da cui nascono scheda e avatar: ogni blocco di
# partite nuove (40 di default) viene deduplicato, si annotano solo le nuove con lo stesso motore e le
# stesse impostazioni, si appendono, si rifanno scheda e avatar (versione vN) e il report delta.
setup_flow_m() {
    local player_db player_db_in new_games new_games_in time_in threads_in hash_in conc_in syzygy_path rc
    echo
    echo "--------------------------------------------------"
    echo "       FLOW M: PLAYER DATABASE UPDATE"
    echo "--------------------------------------------------"
    echo "Adds a block of new games to the database of the player:"
    echo "duplicates out, only the new games annotated with Flow A (same engine and"
    echo "settings as the database), appended, card and avatar made again on the"
    echo "whole database (version vN, the previous ones are kept), delta report with"
    echo "the KPIs of the new block. The new avatar is a candidate: it is promoted"
    echo "when it imitates the player at least as well as the promoted one."
    echo "At least 40 new games are needed (the minimum to find a gap)."
    echo

    PLAYER_NAME=""
    ask PLAYER_NAME "Player name, as written in the PGN (e.g. Di Benedetto, Edoardo): "
    PLAYER_NAME="$(trim "$PLAYER_NAME")"
    if [ -z "$PLAYER_NAME" ]; then
        echo "[ERROR] The player name is needed."
        finish 1
    fi
    CLEAN_NAME="$(clean_name "$PLAYER_NAME")"
    PLAYER_ELO=""
    ask PLAYER_ELO "Player Elo: "
    PLAYER_ELO="$(trim "$PLAYER_ELO")"
    if [ -z "$PLAYER_ELO" ]; then
        echo "[ERROR] The player Elo is needed."
        finish 1
    fi
    player_db="analysis_data/players/$CLEAN_NAME"
    ask player_db_in "Database of the player [Default: $player_db]: "
    [ -n "$player_db_in" ] && player_db="$(clean_path "$player_db_in")"
    new_games="$OUTPUT_DIR/Good_Games_$CLEAN_NAME.pgn"
    [ -f "$new_games" ] || new_games=""
    ask new_games_in "PGN of the new games [Default: $new_games]: "
    [ -n "$new_games_in" ] && new_games="$(clean_path "$new_games_in")"
    if [ -z "$new_games" ]; then
        echo "[ERROR] The PGN of the new games is needed (for instance the good games of Flow I)."
        finish 1
    fi
    if [ ! -f "$ENGINE_ALEXANDER" ]; then
        echo "[WARN] Alexander engine not found!"
        ask ENGINE_ALEXANDER "Enter path to engine: "
        ENGINE_ALEXANDER="$(clean_path "$ENGINE_ALEXANDER")"
    fi
    check_executable "$ENGINE_ALEXANDER"
    echo
    echo "The analysis settings must be those of the database: the first block fixes them."
    TIME_PER_MOVE="2000"
    ask time_in "Time per move (ms) [Default: 2000]: "
    [ -n "$time_in" ] && TIME_PER_MOVE="$time_in"
    THREADS="2"
    ask threads_in "Engine Threads [Default: 2]: "
    [ -n "$threads_in" ] && THREADS="$threads_in"
    HASH="128"
    ask hash_in "Hash Size (MB) [Default: 128]: "
    [ -n "$hash_in" ] && HASH="$hash_in"
    CONCURRENCY="4"
    ask conc_in "Concurrency (Processes) [Default: 4]: "
    [ -n "$conc_in" ] && CONCURRENCY="$conc_in"
    SYZYGY_ARG=()
    ask syzygy_path "Syzygy Path (optional, empty to skip): "
    syzygy_path="$(clean_path "$syzygy_path")"
    [ -n "$syzygy_path" ] && SYZYGY_ARG=(--syzygy-path "$syzygy_path")
    SHASH_ARG=()
    if [[ "$PLAYER_ELO" =~ ^[0-9]+$ ]] && [ "$PLAYER_ELO" -ge 2400 ] && [ -f "$ENGINE_SHASHCHESS" ]; then
        SHASH_ARG=(--shashchess-path "$ENGINE_SHASHCHESS")
    fi

    echo
    echo "STARTING PLAYER DATABASE UPDATE..."
    echo "Player: $PLAYER_NAME (Elo $PLAYER_ELO) - database: \"$player_db\" - new games: \"$new_games\""
    echo

    "${EXE_CMD[@]}" --flusso-m-update --player-name "$PLAYER_NAME" --player-elo "$PLAYER_ELO" --player-db "$player_db" --new-games "$new_games" --engine-path "$ENGINE_ALEXANDER" --traits-ptr "$TRAITS_PTR" --time-per-move "$TIME_PER_MOVE" --threads "$THREADS" --hash "$HASH" --concurrency "$CONCURRENCY" "${SYZYGY_ARG[@]}" "${SHASH_ARG[@]}" --log-file "$OUTPUT_DIR/debug_flow_m.txt"
    rc=$?
    if [ "$rc" -eq 3 ]; then
        echo
        echo "[WARN] DATA NOT SUFFICIENT: not enough new games for a block (see the messages above)."
        exit 3
    fi
    if [ "$rc" -eq 4 ]; then
        echo
        echo "[ERROR] The new games would be annotated with an engine or settings different from the database: see the messages above."
        exit 4
    fi
    finish "$rc"
}

# =========================================================
# [14] SETUP FLUSSO N (CHESS SCHOOL ANNOTATOR)
# =========================================================
# Il database, il giocatore, la scuola, l'Elo e l'output li chiede il programma (--interactive-school);
# qui il motore e i processi. Solo 'eval' (analisi statica): nessun tempo per mossa.
setup_flow_n() {
    local engine_in conc_in
    echo
    echo "--------------------------------------------------"
    echo "       FLOW N: CHESS SCHOOL ANNOTATOR"
    echo "--------------------------------------------------"
    echo "Writes, before each move of the player in a PGN database (annotated"
    echo "or not, also by Flows A, C and D: their comments stay), the view of"
    echo "his chess school (the .ont of Flows A/B): the part of the static"
    echo "analysis of Alexander 10 that the school writes. No search, so no"
    echo "time per move. Without the player or the school the database is"
    echo "written as it is."
    echo
    if [ ! -f "$ENGINE_ALEXANDER" ]; then
        echo "[WARN] Alexander not found at $ENGINE_ALEXANDER"
        ask engine_in "Path to Alexander 10: "
        engine_in="$(clean_path "$engine_in")"
        [ -n "$engine_in" ] && ENGINE_ALEXANDER="$engine_in"
    fi
    check_executable "$ENGINE_ALEXANDER"
    CONCURRENCY="4"
    ask conc_in "Engine processes [Default: 4]: "
    [ -n "$conc_in" ] && CONCURRENCY="$conc_in"

    echo "Starting Flow N, please wait..."
    "$PYTHON_BIN" main.py --flusso-n-school --interactive-school --engine-path "$ENGINE_ALEXANDER" \
        --concurrency "$CONCURRENCY" --log-file "$OUTPUT_DIR/debug_flow_n.txt"
    finish "$?"
}

# =========================================================
# [12] SETUP FLUSSO L (OFFLINE AVATAR CARD)
# =========================================================
# I percorsi sono chiesti dal programma (--interactive-card). Il flusso usa sempre i sorgenti
# Python: un eseguibile compilato in precedenza non contiene assets/flow12.
setup_flow_l() {
    echo
    echo "--------------------------------------------------"
    echo "       FLOW L: OFFLINE AVATAR CARD"
    echo "--------------------------------------------------"
    echo "Adds the board to play against the avatar to the technical card"
    echo "of Flows A/B: the card (.html) and the avatar (.avt) become one"
    echo "standalone HTML, with the engine inside. Nothing is analyzed again."
    echo "The competitive profile of the card (its third tab, written by"
    echo "Flows A/B) stays in it; for an older card, a profile next to it"
    echo "becomes one more tab if it passes the check against its measures."
    echo "If the offline card already exists, you are asked before it is"
    echo "overwritten."
    echo "Needs Python with python-chess. No engine is needed."
    echo

    echo "Starting Flow L, please wait..."
    "$PYTHON_BIN" main.py --flusso-l-card --interactive-card
    finish "$?"
}

# =========================================================
# [11] SETUP FLUSSO K (QUALITY GAMES DOWNLOADER)
# =========================================================
setup_flow_k() {
    local games_count games_count_in games_sources src_choice band out_pgn out_pgn_in
    echo
    echo "--------------------------------------------------"
    echo "       FLOW K: QUALITY GAMES DOWNLOADER"
    echo "--------------------------------------------------"
    echo "Downloads from the web the most recent quality games of an Elo band:"
    echo "both players with the Elo in the band (Beginner 0-1999, Intermediate"
    echo "2000-2199, Advanced 2200-2399, Expert 2400-3189), long time control,"
    echo "over-the-board, real and not too short games, no duplicates."
    echo "Sources: the Lichess broadcasts (the monthly database, kept in"
    echo "analysis_data/lichess_db, and the last days from the Lichess API) and"
    echo "The Week in Chess (kept in analysis_data/twic). Only what is needed is"
    echo "downloaded. The monthly database needs: pip install zstandard"
    echo "No engine is needed."
    echo

    PLAYER_ELO=""
    ask PLAYER_ELO "Elo (the games are taken from its band, e.g. 2450): "
    PLAYER_ELO="$(trim "$PLAYER_ELO")"
    if [ -z "$PLAYER_ELO" ]; then
        echo "[ERROR] The Elo is needed."
        finish 1
    fi

    games_count="100"
    ask games_count_in "Number of games, the most recent ones [Default: 100]: "
    games_count_in="$(trim "$games_count_in")"
    [ -n "$games_count_in" ] && games_count="$games_count_in"

    echo
    echo "Sources:"
    echo "  [1] All: Lichess broadcasts + The Week in Chess"
    echo "  [2] Lichess broadcasts only"
    echo "  [3] The Week in Chess only"
    games_sources="lichess,twic"
    src_choice=""
    ask src_choice "Sources [Default: 1]: "
    case "$(trim "$src_choice")" in
        2) games_sources="lichess" ;;
        3) games_sources="twic" ;;
    esac

    # Il nome della fascia, per il file di default (come nel programma)
    band="Expert"
    case "$PLAYER_ELO" in
        ''|*[!0-9]*) ;;
        *)
            if [ "${#PLAYER_ELO}" -le 4 ]; then
                if [ "$PLAYER_ELO" -le 1999 ]; then band="Beginner"
                elif [ "$PLAYER_ELO" -le 2199 ]; then band="Intermediate"
                elif [ "$PLAYER_ELO" -le 2399 ]; then band="Advanced"
                fi
            fi
            ;;
    esac
    out_pgn="$OUTPUT_DIR/Quality_Games_$band.pgn"
    out_pgn_in=""
    ask out_pgn_in "Games to write (.pgn) [Default: $out_pgn]: "
    out_pgn_in="$(clean_path "$out_pgn_in")"
    [ -n "$out_pgn_in" ] && out_pgn="$out_pgn_in"

    echo
    echo "STARTING QUALITY GAMES DOWNLOADER..."
    echo "Elo: $PLAYER_ELO - band: $band - games: $games_count - sources: $games_sources"
    echo "The report is written next to the games, with the extension .txt"
    echo

    "${EXE_CMD[@]}" --flusso-k-downloader --player-elo "$PLAYER_ELO" --games-count "$games_count" --games-sources "$games_sources" --output-quality-pgn "$out_pgn" --log-file "$OUTPUT_DIR/debug_flow_k.txt"
    finish $?
}

# =========================================================
# [10] SETUP FLUSSO J (REPERTOIRE BUILDER)
# =========================================================
setup_flow_j() {
    local games_db db_arg out_bin out_bin_in
    echo
    echo "--------------------------------------------------"
    echo "       FLOW J: REPERTOIRE BUILDER"
    echo "--------------------------------------------------"
    echo "Builds a Polyglot book (.bin) from a PGN database, with the"
    echo "algorithm of ShashGui: for every position, the moves played,"
    echo "weighted by frequency, wins, draws and Elo. Two kinds of book:"
    echo "  - the repertoire of a player: his moves only (the input of Flow H)"
    echo "  - the book of all the players: every move of every game, from"
    echo "    one or more databases merged (type: all)"
    echo "No engine is needed."
    echo

    PLAYER_NAME=""
    ask PLAYER_NAME "Player name, as written in the PGN (e.g. Di Benedetto, Edoardo), or all for every player: "
    PLAYER_NAME="$(trim "$PLAYER_NAME")"
    if [ -z "$PLAYER_NAME" ]; then
        echo "[ERROR] The player name, or all, is needed."
        finish 1
    fi
    case "$PLAYER_NAME" in
        [aA][lL][lL]) setup_flow_j_all ;;
    esac
    CLEAN_NAME="$(clean_name "$PLAYER_NAME")"

    echo
    echo "PGN database with the player's games:"
    echo "  - a path, or a file name in analysis_data"
    echo "  - Enter: analysis_data/<Name>-<Surname>.pgn, the player's database of Flow I"
    echo "  (the good games of Flow I are in $OUTPUT_DIR/Good_Games_$CLEAN_NAME.pgn)"
    ask games_db "Database [Enter = default]: "
    games_db="$(clean_path "$games_db")"
    db_arg=()
    [ -n "$games_db" ] && db_arg=(--games-db "$games_db")

    # Due repertori dello stesso giocatore (prima e dopo l'apprendimento) vanno scritti con nomi diversi
    out_bin="$OUTPUT_DIR/Repertoire_$CLEAN_NAME.bin"
    ask out_bin_in "Repertoire to write (.bin) [Default: $out_bin]: "
    [ -n "$out_bin_in" ] && out_bin="$(clean_path "$out_bin_in")"

    echo
    echo "STARTING REPERTOIRE BUILDER..."
    echo "Player: $PLAYER_NAME"
    echo

    "${EXE_CMD[@]}" --flusso-j-builder --player-name "$PLAYER_NAME" "${db_arg[@]}" --output-bin "$out_bin" --log-file "$OUTPUT_DIR/debug_flow_j.txt"
    finish $?
}

# Libro di tutti i giocatori: le partite di uno o piu' database fuse insieme
setup_flow_j_all() {
    local games_db default_db min_games min_games_in max_ply_in out_bin out_bin_in part
    local -a max_ply_arg=() parts=() cleaned=()
    echo
    echo "PGN databases to merge: paths, or file names in analysis_data,"
    echo "separated by ; (e.g. all.pgn;twic_2025.pgn). The same game found"
    echo "twice counts once; Chess960 and variant games are left out."
    default_db="$(first_file analysis_data/*.pgn analysis_data/*.PGN)" || default_db="analysis_data/all.pgn"
    ask games_db "Databases [Default: $default_db]: "
    games_db="$(trim "$games_db")"
    if [ -z "$games_db" ]; then
        games_db="$default_db"
    else
        # Ogni database come un percorso digitato (virgolette, apici, "~/")
        IFS=';' read -r -a parts <<< "$games_db"
        for part in "${parts[@]}"; do
            part="$(clean_path "$part")"
            [ -n "$part" ] && cleaned+=("$part")
        done
        games_db="$(IFS=';'; printf '%s' "${cleaned[*]}")"
    fi

    # Con un database grande le mosse giocate una volta sola gonfiano il libro
    min_games="1"
    ask min_games_in "Keep only the moves played at least N times [Default: 1 = all]: "
    min_games_in="$(trim "$min_games_in")"
    [ -n "$min_games_in" ] && min_games="$min_games_in"

    ask max_ply_in "Book depth in plies [Enter = the whole game]: "
    max_ply_in="$(trim "$max_ply_in")"
    [ -n "$max_ply_in" ] && max_ply_arg=(--book-max-ply "$max_ply_in")

    out_bin="$OUTPUT_DIR/Book_All_Players.bin"
    ask out_bin_in "Book to write (.bin) [Default: $out_bin]: "
    [ -n "$out_bin_in" ] && out_bin="$(clean_path "$out_bin_in")"

    echo
    echo "STARTING BOOK BUILDER (ALL THE PLAYERS)..."
    echo "Databases: $games_db"
    echo

    "${EXE_CMD[@]}" --flusso-j-builder --all-players --games-db "$games_db" --book-min-games "$min_games" "${max_ply_arg[@]}" --output-bin "$out_bin" --log-file "$OUTPUT_DIR/debug_flow_j.txt"
    finish $?
}

# =========================================================
# [9] SETUP FLUSSO I (GOOD GAMES COLLECTOR)
# =========================================================
setup_flow_i() {
    local games_db db_arg sources_arg src_choice chesscom_user min_minutes rc use_for_a good_pgn
    echo
    echo "--------------------------------------------------"
    echo "       FLOW I: GOOD GAMES COLLECTOR"
    echo "--------------------------------------------------"
    echo "Takes the games of a player since he reached the nominal Elo"
    echo "of his band (Intermediate 2000, Advanced 2200, Expert 2400;"
    echo "Beginner: all the games) and keeps the good games only:"
    echo "long time control, real and not too short games, opponents"
    echo "worth the game. At least 40 good games are needed."
    echo "No engine is needed."
    echo

    PLAYER_NAME=""
    ask PLAYER_NAME "Player name, as written in the PGN (e.g. Di Benedetto, Edoardo): "
    PLAYER_NAME="$(trim "$PLAYER_NAME")"
    if [ -z "$PLAYER_NAME" ]; then
        echo "[ERROR] The player name is needed."
        finish 1
    fi
    CLEAN_NAME="$(clean_name "$PLAYER_NAME")"

    PLAYER_ELO=""
    ask PLAYER_ELO "Player Elo: "
    PLAYER_ELO="$(trim "$PLAYER_ELO")"
    if [ -z "$PLAYER_ELO" ]; then
        echo "[ERROR] The player Elo is needed."
        finish 1
    fi

    echo
    echo "PGN database with the player's games:"
    echo "  - a path, or a file name in analysis_data"
    echo "  - Enter: analysis_data/<Name>-<Surname>.pgn if it exists, otherwise download online"
    echo "  - online: download the games again"
    ask games_db "Database [Enter = default]: "
    games_db="$(clean_path "$games_db")"
    db_arg=()
    case "$games_db" in
        "") ;;
        [oO][nN][lL][iI][nN][eE]) db_arg=(--games-online) ;;
        *) db_arg=(--games-db "$games_db") ;;
    esac

    # Le fonti online servono solo se le partite vengono scaricate (nessun database indicato)
    sources_arg=()
    case "$games_db" in
        ""|[oO][nN][lL][iI][nN][eE])
            echo
            echo "Online sources, used only if the games are downloaded:"
            echo "  [1] Lichess broadcasts: quick, the last few years"
            echo "  [2] Lichess + The Week in Chess: every weekly issue of TWIC, kept in analysis_data/twic."
            echo "      The first time it downloads them all, one a second: about an hour and 1.5 GB."
            echo "      Later only the new issues are downloaded, and the folder serves for every player."
            echo "  [3] Chess.com only: the games of the player's account on Chess.com"
            src_choice=""
            ask src_choice "Sources [Default: 1]: "
            src_choice="$(trim "$src_choice")"
            case "$src_choice" in
                2) sources_arg=(--games-sources "lichess,twic") ;;
                3) sources_arg=(--games-sources "chesscom") ;;
            esac

            # Chess.com: l'account del giocatore (con le fonti 1 e 2 le sue partite si aggiungono, se c'e')
            echo
            echo "Chess.com account of the player: only its rated games with a long time control are taken;"
            echo "bullet, blitz, rapid and daily games are left out. Their Elo is the Chess.com rating."
            chesscom_user=""
            if [ "$src_choice" = "3" ]; then
                ask chesscom_user "Chess.com account: "
            else
                ask chesscom_user "Chess.com account [Enter = none]: "
            fi
            chesscom_user="$(trim "${chesscom_user//\"/}")"
            if [ -n "$chesscom_user" ]; then
                sources_arg+=(--chesscom-user "$chesscom_user")
                # Su Chess.com le partite lunghe sono poche: la soglia del tempo lungo si puo' abbassare
                echo
                echo "Chess.com: almost all the games there are bullet, blitz or rapid. The good games need a long"
                echo "time control: minimum minutes for each player over 60 moves, for all the games of this run."
                echo "  Enter = 60 (the FIDE standard play); 10 = the rapid games too."
                min_minutes=""
                ask min_minutes "Minimum minutes [Default: 60]: "
                min_minutes="$(trim "$min_minutes")"
                case "$min_minutes" in
                    "") ;;
                    *[!0-9]*) echo "[WARN] '$min_minutes' is not a number of minutes: 60 is used." ;;
                    *) sources_arg+=(--min-game-minutes "$min_minutes") ;;
                esac
            elif [ "$src_choice" = "3" ]; then
                echo "[ERROR] Chess.com needs the player's account."
                finish 1
            fi
            ;;
    esac

    echo
    echo "STARTING GOOD GAMES COLLECTOR..."
    echo "Player: $PLAYER_NAME (Elo $PLAYER_ELO)"
    echo

    good_pgn="$OUTPUT_DIR/Good_Games_$CLEAN_NAME.pgn"
    "${EXE_CMD[@]}" --flusso-i-collector --player-name "$PLAYER_NAME" --player-elo "$PLAYER_ELO" "${db_arg[@]}" "${sources_arg[@]}" --output-good-pgn "$good_pgn" --output-good-report "$OUTPUT_DIR/Good_Games_$CLEAN_NAME.txt" --log-file "$OUTPUT_DIR/debug_flow_i.txt"
    rc=$?

    if [ "$rc" -eq 3 ]; then
        # Non e' un guasto: le partite buone sono meno di quelle che servono
        echo
        echo "[WARN] DATA NOT SUFFICIENT: not enough good games to build an avatar (see the messages above and the report)."
        exit 3
    fi
    if [ "$rc" -eq 0 ]; then
        # Le partite buone sono l'input del Flusso A, che legge analysis_data/all.pgn
        echo
        use_for_a=""
        ask use_for_a "Copy the good games to analysis_data/all.pgn, the default database of Flow A? Flow A also lists them directly. [y/N]: "
        case "$use_for_a" in
            [yY]|[yY][eE][sS])
                if [ -f analysis_data/all.pgn ]; then
                    cp -f analysis_data/all.pgn analysis_data/all.pgn.bak
                    echo "The previous all.pgn is kept as analysis_data/all.pgn.bak"
                fi
                cp -f "$good_pgn" analysis_data/all.pgn
                echo "Copied to analysis_data/all.pgn. In Flow A use the same player name: $PLAYER_NAME"
                echo "To keep the annotated games and update card and avatar block by block, use Flow 13 with $good_pgn"
                ;;
        esac
    fi
    finish "$rc"
}

# =========================================================
# [8] SETUP FLUSSO H (REPERTOIRE ADVISOR)
# =========================================================
setup_flow_h() {
    local book_orig_in book_new_in
    echo
    echo "--------------------------------------------------"
    echo "       FLOW H: REPERTOIRE ADVISOR"
    echo "--------------------------------------------------"
    echo "Compares the original repertoire with the reinforced one and"
    echo "writes the differences as advice for the player: an HTML page"
    echo "for him, a text report and a PGN tree (opening and early"
    echo "middlegame, by Shashin zones)."
    echo "No engine and no hashkeygenerator are needed."
    echo

    BOOK_ORIG="analysis_data/bookOrig.bin"
    ask book_orig_in "Original book (.bin) [Default: $BOOK_ORIG]: "
    [ -n "$book_orig_in" ] && BOOK_ORIG="$(clean_path "$book_orig_in")"

    BOOK_NEW="analysis_data/bookTotalRL.bin"
    ask book_new_in "Reinforced book (.bin) [Default: $BOOK_NEW]: "
    [ -n "$book_new_in" ] && BOOK_NEW="$(clean_path "$book_new_in")"

    # Nome del giocatore: obbligatorio (i consigli sono scritti per lui: titoli e nomi dei file)
    PLAYER_NAME=""
    ask PLAYER_NAME "Player name (e.g. Surname, Name): "
    PLAYER_NAME="$(trim "$PLAYER_NAME")"
    if [ -z "$PLAYER_NAME" ]; then
        echo "[ERROR] The player's name is needed."
        finish 1
    fi
    NAME_ARG=(--player-name "$PLAYER_NAME")
    CLEAN_NAME="$(clean_name "$PLAYER_NAME")"

    # Nome dell'avversario: facoltativo (repertorio preparato contro un avversario specifico)
    OPPONENT_NAME=""
    ask OPPONENT_NAME "Opponent name (optional, for a repertoire against a specific opponent): "
    OPPONENT_NAME="$(trim "$OPPONENT_NAME")"
    OPPONENT_ARG=()
    if [ -n "$OPPONENT_NAME" ]; then
        OPPONENT_ARG=(--opponent-name "$OPPONENT_NAME")
        CLEAN_NAME="${CLEAN_NAME}_vs_$(clean_name "$OPPONENT_NAME")"
    fi

    echo
    echo "STARTING REPERTOIRE ADVISOR..."
    echo "Original book:   \"$BOOK_ORIG\""
    echo "Reinforced book: \"$BOOK_NEW\""
    echo "Scope:           opening and early middlegame"
    echo

    "${EXE_CMD[@]}" --flusso-h-advisor --book-orig "$BOOK_ORIG" --book-new "$BOOK_NEW" "${NAME_ARG[@]}" "${OPPONENT_ARG[@]}" --output-advice-html "$OUTPUT_DIR/Repertoire_Advice_$CLEAN_NAME.html" --output-advice-txt "$OUTPUT_DIR/Repertoire_Advice_$CLEAN_NAME.txt" --output-advice-pgn "$OUTPUT_DIR/Repertoire_Advice_$CLEAN_NAME.pgn" --log-file "$OUTPUT_DIR/debug_flow_h.txt"
    finish $?
}

# =========================================================
# [7] SETUP FLUSSO G (AVATAR ENGINE GENERATOR)
# =========================================================
setup_flow_g() {
    local default_avt avt_in avt_base rc avt_stem default_school school_in
    echo
    echo "--------------------------------------------------"
    echo "       FLOW G: AVATAR ENGINE GENERATOR"
    echo "--------------------------------------------------"
    echo "Builds ONE executable: architecture x86-64-universal (runs on every 64-bit processor, with its best instructions)."
    echo "No GoldDigger variant, no 32-bit build."

    ask PLAYER_NAME "Enter TARGET PLAYER Name: "
    PLAYER_NAME="$(trim "$PLAYER_NAME")"

    default_avt="$(first_file output/*.avt)" || default_avt=""

    ask avt_in "Input Avatar File (.avt) [Default: $default_avt]: "
    if [ -z "$avt_in" ]; then
        INPUT_AVT="$default_avt"
    else
        INPUT_AVT="$(clean_path "$avt_in")"
    fi

    # the chess school of the player (Alexander 10): school_<name>.ont next to the avatar (Flows A/B)
    avt_stem="$(basename "$INPUT_AVT")"
    avt_stem="${avt_stem%.*}"
    default_school="$(dirname "$INPUT_AVT")/school_${avt_stem#avatar_}.ont"
    [ -f "$default_school" ] || default_school="none"
    school_in=""
    ask school_in "Chess school of the player (.ont, none = base ontology) [Default: $default_school]: "
    if [ -z "$school_in" ]; then
        INPUT_SCHOOL="$default_school"
    else
        INPUT_SCHOOL="$(clean_path "$school_in")"
    fi

    ask PLAYER_ELO "Enter target ELO for the Engine (e.g. 1800): "
    [ -z "$PLAYER_ELO" ] && PLAYER_ELO="1600"

    ask ALEX_REPO "Enter path to Alexander Repository: "
    ALEX_REPO="$(clean_path "$ALEX_REPO")"

    echo
    echo "STARTING AVATAR ENGINE GENERATOR..."
    echo "Avatar File:     \"$INPUT_AVT\""
    echo "Chess School:    \"$INPUT_SCHOOL\""
    echo "Alexander Repo:  \"$ALEX_REPO\""
    echo "Player Name:     \"$PLAYER_NAME\""
    echo "Target ELO:      $PLAYER_ELO"
    echo "Build:           x86-64-universal only"
    echo

    "${EXE_CMD[@]}" --flusso-g-generator --input-avt "$INPUT_AVT" --input-school "$INPUT_SCHOOL" --alexander-repo "$ALEX_REPO" --player-name "$PLAYER_NAME" --player-elo "$PLAYER_ELO"
    rc=$?
    if [ "$rc" -eq 0 ]; then
        avt_base="$(basename "$INPUT_AVT")"
        avt_base="${avt_base%.*}"
        echo "Executable:      \"$ALEX_REPO/src/${avt_base}-universal\""
    fi
    finish "$rc"
}

# =========================================================
# [6] SETUP FLUSSO F (EXPERIENCE IMPROVER BATCH)
# =========================================================
setup_flow_f() {
    local default_exp exp_in src_in out_exp_in conc_in
    echo
    echo "--------------------------------------------------"
    echo "       FLOW F: EXPERIENCE IMPROVER BATCH"
    echo "--------------------------------------------------"

    # 1. Selezione PGN (Interattiva)
    select_interactive_pgn

    # 2. Selezione file Experience (.exp)
    default_exp="analysis_data/experience.exp"
    ask exp_in "Input Experience (.exp) [Default: $default_exp]: "
    if [ -z "$exp_in" ]; then
        INPUT_EXP="$default_exp"
    else
        INPUT_EXP="$(clean_path "$exp_in")"
    fi

    # 3. Selezione eseguibile Hashkeygenerator
    if [ ! -f "$HASHKEY_GENERATOR" ]; then
        echo "[WARN] hashkeygenerator not found at $HASHKEY_GENERATOR"
        ask HASHKEY_GENERATOR "Enter path to hashkeygenerator executable: "
        HASHKEY_GENERATOR="$(clean_path "$HASHKEY_GENERATOR")"
    fi
    check_executable "$HASHKEY_GENERATOR"

    # 4. Filtro Sorgente Tratti (H o NN)
    SOURCE_FILTER="H"
    ask src_in "Source Filter (H for Human, NN for Neural) [Default: H]: "
    case "$src_in" in
        [nN][nN]) SOURCE_FILTER="NN" ;;
    esac

    OUT_EXP="$OUTPUT_DIR/improved_experience.exp"
    ask out_exp_in "Output Experience file [Default: $OUT_EXP]: "
    [ -n "$out_exp_in" ] && OUT_EXP="$(clean_path "$out_exp_in")"

    CONCURRENCY="4"
    ask conc_in "Concurrency [Default: 4]: "
    [ -n "$conc_in" ] && CONCURRENCY="$conc_in"

    echo
    echo "STARTING EXPERIENCE IMPROVER BATCH..."
    echo "Input PGN:       \"$PGN_FILE\""
    echo "Input EXP:       \"$INPUT_EXP\""
    echo "Output EXP:      \"$OUT_EXP\""
    echo "Hashkey Gen:     \"$HASHKEY_GENERATOR\""
    echo "Traits DB:       \"$TRAITS_PTR\""
    echo "Source Filter:   $SOURCE_FILTER"
    echo

    "${EXE_CMD[@]}" "$PGN_FILE" --flusso-f-batch --input-exp "$INPUT_EXP" --output-exp "$OUT_EXP" --hashkey-generator "$HASHKEY_GENERATOR" --traits-ptr "$TRAITS_PTR" --source-filter "$SOURCE_FILTER" --concurrency "$CONCURRENCY"
    finish $?
}

# =========================================================
# [5] SETUP FLUSSO E (DB IMPROVER BATCH)
# =========================================================
setup_flow_e() {
    local out_in ply_in conc_in threads_in hash_in syzygy elo_report elo_player elo_who
    echo
    echo "--------------------------------------------------"
    echo "       FLOW E: DB IMPROVER BATCH"
    echo "--------------------------------------------------"
    echo "Cuts every game (at the ply limit, or when the endgame starts),"
    echo "evaluates the last position and rewrites the result."
    echo "The result is the one of the Win Probability of White there:"
    echo "50% (Capablanca zone) is a draw, above 50% White wins, below"
    echo "50% Black wins. Checkmate, stalemate and repetition come first."
    echo "The Elo then follows the new results: the games are taken in"
    echo "order of date, from the oldest one, and the points that the"
    echo "changed results give or take are carried into the Elo of the"
    echo "games that follow: of one player (his name) or of both players"
    echo "of every game (both), game after game."
    echo "In a match between engines (ShashGui, Cute Chess) the Elo is"
    echo "the label of the GUI: it is computed again from all the results."
    echo "The Elo report is written next to the output PGN."
    echo

    # 1. Selezione PGN (Interattiva)
    select_interactive_pgn

    # Controllo Motore ShashChess
    if [ ! -f "$ENGINE_SHASHCHESS" ]; then
        echo "[WARN] ShashChess engine not found!"
        ask ENGINE_SHASHCHESS "Enter path to ShashChess engine: "
        ENGINE_SHASHCHESS="$(clean_path "$ENGINE_SHASHCHESS")"
    fi
    check_executable "$ENGINE_SHASHCHESS"
    ENGINE_PATH="$ENGINE_SHASHCHESS"

    OUT_FILE="$OUTPUT_DIR/improved_database.pgn"
    ask out_in "Output PGN [Default: $OUT_FILE]: "
    [ -n "$out_in" ] && OUT_FILE="$(clean_path "$out_in")"

    MAX_PLY="60"
    ask ply_in "Max Ply limit (e.g. 60) [Default: 60]: "
    [ -n "$ply_in" ] && MAX_PLY="$ply_in"

    CONCURRENCY="4"
    ask conc_in "Concurrency [Default: 4]: "
    [ -n "$conc_in" ] && CONCURRENCY="$conc_in"

    THREADS="1"
    ask threads_in "Engine Threads [Default: 1]: "
    [ -n "$threads_in" ] && THREADS="$threads_in"

    HASH="128"
    ask hash_in "Hash Size MB [Default: 128]: "
    [ -n "$hash_in" ] && HASH="$hash_in"

    # Syzygy Path (Opzionale)
    SYZYGY_ARG=()
    ask syzygy "Syzygy Path (Empty to skip): "
    syzygy="$(clean_path "$syzygy")"
    [ -n "$syzygy" ] && SYZYGY_ARG=(--syzygy-path "$syzygy")

    # Di chi si aggiorna l'Elo (--player-name): il nome di un giocatore (solo il suo Elo), both
    # (entrambi i giocatori di ogni partita, partita dopo partita) oppure Invio (scelta automatica)
    echo
    echo "Whose Elo is updated after the adjudication:"
    echo "  - a player's name, as written in the PGN: his Elo only (the opponents keep the Elo of the PGN)"
    echo "  - both: the Elo of both players of every game, game after game"
    echo "  - Enter: automatic (the player of the database, if there is one; otherwise every player)"
    ELO_PLAYER_ARG=()
    elo_who="automatic"
    ask elo_player "Player name, or both [Enter = automatic]: "
    elo_player="$(trim "${elo_player//\"/}")"
    if [ -n "$elo_player" ]; then
        ELO_PLAYER_ARG=(--player-name "$elo_player")
        case "$elo_player" in
            [bB][oO][tT][hH]) elo_who="both players of every game" ;;
            *) elo_who="$elo_player (his Elo only)" ;;
        esac
    fi

    # Il rapporto dell'aggiornamento Elo sta accanto al PGN in uscita: <nome senza estensione>_elo.txt
    elo_report="$OUT_FILE"
    case "${OUT_FILE##*/}" in
        ?*.*) elo_report="${OUT_FILE%.*}" ;;
    esac
    elo_report="${elo_report}_elo.txt"

    echo
    echo "STARTING DB IMPROVER BATCH..."
    echo "Input: \"$PGN_FILE\""
    echo "Output: \"$OUT_FILE\""
    echo "Elo report: \"$elo_report\""
    echo "Elo of: $elo_who"
    echo "Engine: \"$ENGINE_PATH\""
    echo

    "${EXE_CMD[@]}" "$PGN_FILE" --flusso-e-batch --engine-path "$ENGINE_PATH" --output-pgn "$OUT_FILE" --max-ply "$MAX_PLY" --concurrency "$CONCURRENCY" --threads "$THREADS" --hash "$HASH" "${SYZYGY_ARG[@]}" "${ELO_PLAYER_ARG[@]}"
    finish $?
}

# =========================================================
# [4] SETUP FLUSSO D (CORRECTIVE COACH)
# =========================================================
setup_flow_d() {
    local conc_in time_in threads_in hash_in syzygy
    echo
    echo "--------------------------------------------------"
    echo "       FLOW D: NN STORY ANALYZED"
    echo "--------------------------------------------------"
    echo "Requirements: "
    echo " 1. ShashChess Engine (NNUE)"
    echo " 2. Internet Connection (ChessDB)"
    echo " 3. traits.ptr (Positional Traits SQLite DB)"
    echo

    # Selezione PGN (Standard)
    select_standard_pgn

    # Controllo Motore ShashChess
    if [ ! -f "$ENGINE_SHASHCHESS" ]; then
        echo "[WARN] ShashChess not found at $ENGINE_SHASHCHESS"
        ask ENGINE_SHASHCHESS "Enter path to ShashChess executable: "
        ENGINE_SHASHCHESS="$(clean_path "$ENGINE_SHASHCHESS")"
    fi
    check_executable "$ENGINE_SHASHCHESS"

    # Controllo Traits (.ptr)
    if [ ! -f "$TRAITS_PTR" ]; then
        echo "[WARN] traits.ptr not found at $TRAITS_PTR"
    fi

    # Configurazione Specifica D
    CONCURRENCY="4"
    ask conc_in "Concurrency [Default: 4]: "
    [ -n "$conc_in" ] && CONCURRENCY="$conc_in"

    # Parametro Tempo per Mossa
    TIME_PER_MOVE="1000"
    ask time_in "Time per move (ms) [Default: 1000]: "
    [ -n "$time_in" ] && TIME_PER_MOVE="$time_in"

    THREADS="1"
    ask threads_in "Engine Threads [Default: 1]: "
    [ -n "$threads_in" ] && THREADS="$threads_in"

    HASH="128"
    ask hash_in "Hash Size MB [Default: 128]: "
    [ -n "$hash_in" ] && HASH="$hash_in"

    SYZYGY_ARG=()
    ask syzygy "Syzygy Path (Empty to skip): "
    syzygy="$(clean_path "$syzygy")"
    [ -n "$syzygy" ] && SYZYGY_ARG=(--syzygy-path "$syzygy")

    OUT_FILE="$OUTPUT_DIR/corrective_coach.pgn"
    LOG_FILE="$OUTPUT_DIR/debug_flow_d.txt"

    echo
    echo "STARTING CORRECTIVE COACHING..."
    echo "Input: \"$PGN_FILE\""
    echo "Engine: \"$ENGINE_SHASHCHESS\""
    echo "Traits: \"$TRAITS_PTR\""
    echo "Time: $TIME_PER_MOVE ms"
    echo

    # Esecuzione D
    "${EXE_CMD[@]}" "$PGN_FILE" --only-flow-d-strategy --engine-path "$ENGINE_SHASHCHESS" \
        --concurrency "$CONCURRENCY" --time-per-move "$TIME_PER_MOVE" --output-detailed-pgn "$OUT_FILE" \
        --traits-ptr "$TRAITS_PTR" --threads "$THREADS" --hash "$HASH" "${SYZYGY_ARG[@]}" --log-file "$LOG_FILE" \
        --verbose
    finish $?
}

# =========================================================
# [1, 3] SETUP FLUSSO STANDARD (A / C)
# =========================================================
setup_standard() {
    local time_in threads_in hash_in conc_in syzygy_path

    # Scelta del database delle partite: i PGN di analysis_data e le partite buone del Flusso I
    choose_database "GAMES DATABASE" "$PGN_FILE" analysis_data/*.pgn analysis_data/*.PGN "$OUTPUT_DIR"/Good_Games_*.pgn

    # Controllo Motore Alexander
    if [ ! -f "$ENGINE_ALEXANDER" ]; then
        echo "[WARN] Alexander engine not found!"
        ask ENGINE_ALEXANDER "Enter path to engine: "
        ENGINE_ALEXANDER="$(clean_path "$ENGINE_ALEXANDER")"
    fi
    check_executable "$ENGINE_ALEXANDER"
    ENGINE_PATH="$ENGINE_ALEXANDER"

    # Configurazione Avanzata A/C
    echo
    echo "--------------------------------------------------"
    echo "             ADVANCED SETTINGS"
    echo "--------------------------------------------------"
    TIME_PER_MOVE="2000"
    ask time_in "Time per move (ms) [Default: 2000]: "
    [ -n "$time_in" ] && TIME_PER_MOVE="$time_in"
    THREADS="2"
    ask threads_in "Engine Threads [Default: 2]: "
    [ -n "$threads_in" ] && THREADS="$threads_in"
    HASH="128"
    ask hash_in "Hash Size (MB) [Default: 128]: "
    [ -n "$hash_in" ] && HASH="$hash_in"
    CONCURRENCY="4"
    [ "$ANALYSIS_MODE" = "3" ] && CONCURRENCY="20"
    ask conc_in "Concurrency (Processes) [Default: $CONCURRENCY]: "
    [ -n "$conc_in" ] && CONCURRENCY="$conc_in"
    SYZYGY_ARG=()
    ask syzygy_path "Syzygy Path (optional, empty to skip): "
    syzygy_path="$(clean_path "$syzygy_path")"
    [ -n "$syzygy_path" ] && SYZYGY_ARG=(--syzygy-path "$syzygy_path")

    VARIETY="Off"
    LICHESS_ARG=()
    TIME_AN_ARG=()
    if [ "$ANALYSIS_MODE" = "3" ]; then
        LICHESS_ARG=(--include-lichess)
        TIME_AN_ARG=(--enable-time-analysis)
    fi

    player_params
}

# =========================================================
# [2] SETUP FLUSSO B (REPORT ONLY)
# =========================================================
setup_flow_b() {
    local candidate snap_in conc_in clocks_in time_in
    local -a annotated=()
    # Scelta del database annotato: i PGN prodotti dal Flusso A (<nome>_annotated_<giocatore>.pgn),
    # dal piu' recente. In output finiscono anche i PGN degli altri flussi: si usano solo se
    # non ce n'e' nessuno annotato.
    while IFS= read -r candidate; do
        annotated+=("$candidate")
    done < <(ls -t "$OUTPUT_DIR"/*_annotated_*.pgn 2>/dev/null)
    if [ "${#annotated[@]}" -eq 0 ]; then
        while IFS= read -r candidate; do
            annotated+=("$candidate")
        done < <(ls -t "$OUTPUT_DIR"/*.pgn "$OUTPUT_DIR"/*.PGN 2>/dev/null)
    fi
    choose_database "ANNOTATED GAMES DATABASE (output of Flow A, newest first)" "${annotated[0]:-}" "${annotated[@]}"

    # Il profilo degli errori dell'avatar fa giocare Alexander con l'avatar: serve il motore
    if [ ! -f "$ENGINE_ALEXANDER" ]; then
        echo "[WARN] Alexander engine not found!"
        ask ENGINE_ALEXANDER "Enter path to engine: "
        ENGINE_ALEXANDER="$(clean_path "$ENGINE_ALEXANDER")"
    fi
    check_executable "$ENGINE_ALEXANDER"
    ENGINE_PATH="$ENGINE_ALEXANDER"
    CONCURRENCY="4"
    ask conc_in "Concurrency (Processes) [Default: $CONCURRENCY]: "
    [ -n "$conc_in" ] && CONCURRENCY="$conc_in"
    # Tempo per mossa del Flusso A: il profilo degli errori fa giocare l'avatar a quel tempo. Le partite
    # annotate dalle versioni recenti lo scrivono nell'intestazione AnnotatorProfile e vale quello: questo
    # serve solo per un PGN annotato da una versione che non lo scriveva.
    TIME_PER_MOVE="2000"
    ask time_in "Time per move used by Flow A (ms), only for a PGN that does not record it [Default: $TIME_PER_MOVE]: "
    [ -n "$time_in" ] && TIME_PER_MOVE="$time_in"
    ENGINE_ARG=(--concurrency "$CONCURRENCY" --time-per-move "$TIME_PER_MOVE")
    echo "Use the same ELO given to Flow A: the engine is set on the player's Elo."

    # Seconda fotografia per l'avatar (campo ACA del PGN annotato): serve ai PGN annotati da una
    # versione precedente del Flusso A. Usa solo la valutazione statica del motore (nessuna ricerca):
    # il Flusso A non va rilanciato. Il PGN precedente resta come <nome>.pgn.bak.
    SNAPSHOT_ARG=()
    ask snap_in "Add the after-move snapshot? (only for a PGN annotated by an older version; static evaluation only) [y/N]: "
    case "$(trim "$snap_in")" in
        [yY]|[yY][eE][sS]) SNAPSHOT_ARG=(--add-after-snapshot) ;;
    esac

    # Tempi di riflessione ([%clk] / [%emt]) per il terzo tab della scheda, la gestione del tempo:
    # il Flusso A li conserva nel PGN annotato, un PGN annotato da una versione precedente li ha
    # persi. Si ricopiano dal PGN originale (nessun motore, pochi secondi); il PGN annotato viene
    # riscritto e il precedente resta come <nome>.pgn.bak.
    CLOCKS_ARG=()
    ask clocks_in "Original PGN to copy the clock times from (only for a PGN annotated by an older version; Enter = skip): "
    clocks_in="$(clean_path "$clocks_in")"
    if [ -n "$clocks_in" ]; then
        if [ -f "$clocks_in" ]; then
            CLOCKS_ARG=(--clocks-from "$clocks_in")
        else
            echo "[WARN] \"$clocks_in\" not found: the clock times are not copied."
        fi
    fi

    player_params
}

# =========================================================
# PARAMETRI GIOCATORE & ESECUZIONE (A / B / C)
# =========================================================
player_params() {
    local max_ex_in shash_in
    echo
    echo "--------------------------------------------------"
    ask PLAYER_ELO "Enter ELO (default 1600): "
    [ -z "$PLAYER_ELO" ] && PLAYER_ELO="1600"

    # Trace dei motori delle posizioni da studiare (scheda tecnica, Flussi A e B): l'output del
    # comando 'eval' di Alexander per tutti; per la scuola Expert (Elo 2400 e oltre) anche ShashChess.
    SHASH_ARG=()
    if [ "$ANALYSIS_MODE" != "3" ] && [[ "$PLAYER_ELO" =~ ^[0-9]+$ ]] && [ "$PLAYER_ELO" -ge 2400 ]; then
        if [ ! -f "$ENGINE_SHASHCHESS" ]; then
            echo "[INFO] Expert school: ShashChess gives the second engine trace of the positions to study."
            ask shash_in "Path to ShashChess [Enter = only Alexander's trace]: "
            shash_in="$(clean_path "$shash_in")"
            [ -n "$shash_in" ] && ENGINE_SHASHCHESS="$shash_in"
        fi
        if [ -f "$ENGINE_SHASHCHESS" ]; then
            check_executable "$ENGINE_SHASHCHESS"
            SHASH_ARG=(--shashchess-path "$ENGINE_SHASHCHESS")
            echo "[INFO] Engine traces: Alexander and ShashChess ($ENGINE_SHASHCHESS)."
        else
            echo "[INFO] Engine traces: Alexander only."
        fi
    fi

    # --- MODIFICA FLUSSO C ---
    MAX_EXAMPLES="5"
    if [ "$ANALYSIS_MODE" != "3" ]; then
        ask max_ex_in "Enter Max Examples per category (default 5): "
        [ -n "$max_ex_in" ] && MAX_EXAMPLES="$max_ex_in"
    fi

    if [ "$ANALYSIS_MODE" = "3" ]; then
        PLAYER_NAME="Narrative"
        CLEAN_NAME="Narrative"
    else
        ask PLAYER_NAME "Enter TARGET PLAYER Name: "
        PLAYER_NAME="$(trim "$PLAYER_NAME")"
        CLEAN_NAME="$(clean_name "$PLAYER_NAME")"
    fi

    echo
    echo "STARTING ANALYSIS..."
    echo "Input: \"$PGN_FILE\""
    echo

    CMD_BASE=("${EXE_CMD[@]}" "$PGN_FILE" --traits-ptr "$TRAITS_PTR" --player-elo "$PLAYER_ELO")

    case "$ANALYSIS_MODE" in
        1)  # Esecuzione A
            "${CMD_BASE[@]}" --mode analyze --player-name "$PLAYER_NAME" --output-avatar "$OUTPUT_DIR/avatar_$CLEAN_NAME.avt" --output-report "$OUTPUT_DIR/report_$CLEAN_NAME.html" --engine-path "$ENGINE_PATH" --concurrency "$CONCURRENCY" --time-per-move "$TIME_PER_MOVE" --threads "$THREADS" --hash "$HASH" --variety "$VARIETY" "${SYZYGY_ARG[@]}" "${SHASH_ARG[@]}" --max-examples "$MAX_EXAMPLES" --log-file "$OUTPUT_DIR/debug_flow_a.txt" --verbose
            finish $?
            ;;
        2)  # Esecuzione B
            "${CMD_BASE[@]}" --mode generate --player-name "$PLAYER_NAME" --output-avatar "$OUTPUT_DIR/avatar_$CLEAN_NAME.avt" --output-report "$OUTPUT_DIR/report_$CLEAN_NAME.html" --engine-path "$ENGINE_PATH" "${SNAPSHOT_ARG[@]}" "${CLOCKS_ARG[@]}" "${SHASH_ARG[@]}" "${ENGINE_ARG[@]}" --no-cache --max-examples "$MAX_EXAMPLES" --log-file "$OUTPUT_DIR/debug_flow_b.txt" --verbose
            finish $?
            ;;
        3)  # Esecuzione C
            "${CMD_BASE[@]}" --only_detailed_human_analysis --output-detailed-pgn "$OUTPUT_DIR/story.pgn" --engine-path "$ENGINE_PATH" --concurrency "$CONCURRENCY" --time-per-move "$TIME_PER_MOVE" --threads "$THREADS" --hash "$HASH" --variety "$VARIETY" "${SYZYGY_ARG[@]}" "${LICHESS_ARG[@]}" "${TIME_AN_ARG[@]}" --log-file "$OUTPUT_DIR/debug_flow_c.txt" --verbose
            finish $?
            ;;
    esac
}

# --- MENU ---
while true; do
    echo
    echo "[1] FLOW A: FULL ANALYSIS AND GENERATION (Annotated PGN + Avatar + Chess school + Report)"
    echo "[2] FLOW B: GENERATION (From Annotated PGN: Avatar + Chess school + Report)"
    echo "[3] FLOW C: HUMAN STORY ANALYZED (Detailed Human Analysis)"
    echo "[4] FLOW D: NN STORY ANALYZED (Detailed Neural Networks Analysis)"
    echo "[5] FLOW E: DB IMPROVER BATCH (Truncate, Evaluate, Adjudicate and Update the Elo)"
    echo "[6] FLOW F: EXPERIENCE IMPROVER BATCH (Enhance .exp using PGN and Traits)"
    echo "[7] FLOW G: AVATAR ENGINE GENERATOR (Compile Custom Engine: one x86-64-universal executable, avatar and chess school built in)"
    echo "[8] FLOW H: REPERTOIRE ADVISOR (Two Polyglot books: Advice HTML + TXT + PGN)"
    echo "[9] FLOW I: GOOD GAMES COLLECTOR (Player's good games for Flow A: PGN + Report)"
    echo "[10] FLOW J: REPERTOIRE BUILDER (Polyglot .bin: a player's repertoire, or the book of all the players)"
    echo "[11] FLOW K: QUALITY GAMES DOWNLOADER (The most recent long games of an Elo band: PGN + Report)"
    echo "[12] FLOW L: OFFLINE AVATAR CARD (Technical card HTML + Avatar .avt: one standalone HTML to play against the avatar)"
    echo "[13] FLOW M: PLAYER DATABASE UPDATE (A block of new games: only the new ones annotated, card + avatar by version, KPIs)"
    echo "[14] FLOW N: CHESS SCHOOL ANNOTATOR (PGN + Chess school .ont: his school's view before each move of the player)"
    echo
    if ! ask ANALYSIS_MODE "Select Flow (1-14): "; then
        # Input finito senza una scelta: si esce invece di ripetere il menu all'infinito
        [ -z "$ANALYSIS_MODE" ] && exit 1
    fi
    ANALYSIS_MODE="$(trim "$ANALYSIS_MODE")"

    # Validazione Input e Smistamento
    case "$ANALYSIS_MODE" in
        1|3) setup_standard ;;
        2) setup_flow_b ;;
        4) setup_flow_d ;;
        5) setup_flow_e ;;
        6) setup_flow_f ;;
        7) setup_flow_g ;;
        8) setup_flow_h ;;
        9) setup_flow_i ;;
        10) setup_flow_j ;;
        11) setup_flow_k ;;
        12) setup_flow_l ;;
        13) setup_flow_m ;;
        14) setup_flow_n ;;
        *) echo "Invalid selection. Try again." ;;
    esac
done
