@echo off
chcp 65001 >nul
setlocal enabledelayedexpansion

:: Force Python to write immediately to stdout
set PYTHONUNBUFFERED=1

echo ==================================================
echo ALEXANDER AVATAR ANALYZER - ULTIMATE EDITION
echo ==================================================
echo.
:: --- CONFIGURAZIONE BASE ---
set "EXE_PATH=python main.py"
:: Se esiste l'eseguibile compilato, usalo (togli il commento sotto se serve)
:: set "EXE_PATH=dist\AlexanderAvatarAnalyzer.exe"

set "PGN_FILE=analysis_data\all.pgn"
set "TRAITS_PTR=analysis_data\traits.ptr"
set "OUTPUT_DIR=output"

:: Motori ed Eseguibili
set "ENGINE_ALEXANDER=chess_engines\alexander.exe"
set "ENGINE_SHASHCHESS=chess_engines\shashchess.exe"
set "HASHKEY_GENERATOR=chess_engines\hashkeygenerator.exe"

:: --- CONTROLLI AMBIENTALI ---
if not exist "analysis_data" mkdir analysis_data
if not exist "chess_engines" mkdir chess_engines
if not exist "output" mkdir output

:: --- MENU ---
:MENU
echo.
echo [1] FLOW A: FULL ANALYSIS AND GENERATION (Annotated PGN + Avatar + Chess school + Report)
echo [2] FLOW B: GENERATION (From Annotated PGN: Avatar + Chess school + Report)
echo [3] FLOW C: HUMAN STORY ANALYZED (Detailed Human Analysis)
echo [4] FLOW D: NN STORY ANALYZED (Detailed Neural Networks Analysis)
echo [5] FLOW E: DB IMPROVER BATCH (Truncate, Evaluate, Adjudicate and Update the Elo)
echo [6] FLOW F: EXPERIENCE IMPROVER BATCH (Enhance .exp using PGN and Traits)
echo [7] FLOW G: AVATAR ENGINE GENERATOR (Compile Custom Engine: one x86-64-universal executable, avatar and chess school built in)
echo [8] FLOW H: REPERTOIRE ADVISOR (Two Polyglot books: Advice HTML + TXT + PGN)
echo [9] FLOW I: GOOD GAMES COLLECTOR (Player's good games for Flow A: PGN + Report)
echo [10] FLOW J: REPERTOIRE BUILDER (Polyglot .bin: a player's repertoire, or the book of all the players)
echo [11] FLOW K: QUALITY GAMES DOWNLOADER (The most recent long games of an Elo band: PGN + Report)
echo [12] FLOW L: OFFLINE AVATAR CARD (Technical card HTML + Avatar .avt: one standalone HTML to play against the avatar)
echo [13] FLOW M: PLAYER DATABASE UPDATE (A block of new games: only the new ones annotated, card + avatar by version, KPIs)
echo [14] FLOW N: CHESS SCHOOL ANNOTATOR (PGN + Chess school .ont: his school's view before each move of the player)
echo.
set /p "ANALYSIS_MODE=Select Flow (1-14): "

:: Validazione Input e Smistamento Immediato (GOTO)
if "!ANALYSIS_MODE!"=="1" goto :SETUP_STANDARD
if "!ANALYSIS_MODE!"=="2" goto :SETUP_FLOW_B
if "!ANALYSIS_MODE!"=="3" goto :SETUP_STANDARD
if "!ANALYSIS_MODE!"=="4" goto :SETUP_FLOW_D
if "!ANALYSIS_MODE!"=="5" goto :SETUP_FLOW_E
if "!ANALYSIS_MODE!"=="6" goto :SETUP_FLOW_F
if "!ANALYSIS_MODE!"=="7" goto :SETUP_FLOW_G
if "!ANALYSIS_MODE!"=="8" goto :SETUP_FLOW_H
if "!ANALYSIS_MODE!"=="9" goto :SETUP_FLOW_I
if "!ANALYSIS_MODE!"=="10" goto :SETUP_FLOW_J
if "!ANALYSIS_MODE!"=="11" goto :SETUP_FLOW_K
if "!ANALYSIS_MODE!"=="12" goto :SETUP_FLOW_L
if "!ANALYSIS_MODE!"=="13" goto :SETUP_FLOW_M
if "!ANALYSIS_MODE!"=="14" goto :SETUP_FLOW_N

:: Se input non valido, resetta
echo Invalid selection. Try again.
goto :MENU

:: =========================================================
:: [13] SETUP FLUSSO M (PLAYER DATABASE UPDATE)
:: =========================================================
:: Il database del giocatore conserva le partite annotate da cui nascono scheda e avatar: ogni blocco di
:: partite nuove (40 di default) viene deduplicato, si annotano solo le nuove con lo stesso motore e le
:: stesse impostazioni, si appendono, si rifanno scheda e avatar (versione vN) e il report delta.
:SETUP_FLOW_M
echo.
echo --------------------------------------------------
echo        FLOW M: PLAYER DATABASE UPDATE
echo --------------------------------------------------
echo Adds a block of new games to the database of the player:
echo duplicates out, only the new games annotated with Flow A (same engine and
echo settings as the database), appended, card and avatar made again on the
echo whole database (version vN, the previous ones are kept), delta report with
echo the KPIs of the new block. The new avatar is a candidate: it is promoted
echo when it imitates the player at least as well as the promoted one.
echo At least 40 new games are needed (the minimum to find a gap).
echo.
set "PLAYER_NAME="
set /p "PLAYER_NAME=Player name, as written in the PGN (e.g. Di Benedetto, Edoardo): "
if "!PLAYER_NAME!"=="" echo [ERROR] The player name is needed.
if "!PLAYER_NAME!"=="" goto :FLOW_I_FAILED
set "CLEAN_NAME=!PLAYER_NAME: =_!"
set "CLEAN_NAME=!CLEAN_NAME:.=_!"
set "CLEAN_NAME=!CLEAN_NAME:,=_!"
set "PLAYER_ELO="
set /p "PLAYER_ELO=Player Elo: "
if "!PLAYER_ELO!"=="" echo [ERROR] The player Elo is needed.
if "!PLAYER_ELO!"=="" goto :FLOW_I_FAILED
set "PLAYER_DB=analysis_data\players\!CLEAN_NAME!"
set "PLAYER_DB_IN="
set /p "PLAYER_DB_IN=Database of the player [Default: !PLAYER_DB!]: "
if not "!PLAYER_DB_IN!"=="" set "PLAYER_DB=!PLAYER_DB_IN:"=!"
set "NEW_GAMES=!OUTPUT_DIR!\Good_Games_!CLEAN_NAME!.pgn"
if not exist "!NEW_GAMES!" set "NEW_GAMES="
set "NEW_GAMES_IN="
set /p "NEW_GAMES_IN=PGN of the new games [Default: !NEW_GAMES!]: "
if not "!NEW_GAMES_IN!"=="" set "NEW_GAMES=!NEW_GAMES_IN:"=!"
if "!NEW_GAMES!"=="" echo [ERROR] The PGN of the new games is needed (for instance the good games of Flow I).
if "!NEW_GAMES!"=="" goto :FLOW_I_FAILED
if not exist "!ENGINE_ALEXANDER!" (
    echo [WARN] Alexander engine not found!
    set /p "ENGINE_ALEXANDER=Enter path to engine: "
    set "ENGINE_ALEXANDER=!ENGINE_ALEXANDER:"=!"
)
echo.
echo The analysis settings must be those of the database: the first block fixes them.
set "TIME_PER_MOVE=2000"
set "TIME_IN="
set /p "TIME_IN=Time per move (ms) [Default: 2000]: "
if not "!TIME_IN!"=="" set "TIME_PER_MOVE=!TIME_IN!"
set "THREADS=2"
set "THREADS_IN="
set /p "THREADS_IN=Engine Threads [Default: 2]: "
if not "!THREADS_IN!"=="" set "THREADS=!THREADS_IN!"
set "HASH=128"
set "HASH_IN="
set /p "HASH_IN=Hash Size (MB) [Default: 128]: "
if not "!HASH_IN!"=="" set "HASH=!HASH_IN!"
set "CONCURRENCY=4"
set "CONC_IN="
set /p "CONC_IN=Concurrency (Processes) [Default: 4]: "
if not "!CONC_IN!"=="" set "CONCURRENCY=!CONC_IN!"
set "SYZYGY_ARG="
set "SYZYGY_PATH="
set /p "SYZYGY_PATH=Syzygy Path (optional, empty to skip): "
if not "!SYZYGY_PATH!"=="" set "SYZYGY_ARG=--syzygy-path "!SYZYGY_PATH!""
set "SHASH_ARG="
if !PLAYER_ELO! GEQ 2400 if exist "!ENGINE_SHASHCHESS!" set "SHASH_ARG=--shashchess-path "!ENGINE_SHASHCHESS!""
echo.
echo STARTING PLAYER DATABASE UPDATE...
echo Player: !PLAYER_NAME! (Elo !PLAYER_ELO!) - database: "!PLAYER_DB!" - new games: "!NEW_GAMES!"
echo.
!EXE_PATH! --flusso-m-update --player-name "!PLAYER_NAME!" --player-elo !PLAYER_ELO! --player-db "!PLAYER_DB!" --new-games "!NEW_GAMES!" --engine-path "!ENGINE_ALEXANDER!" --traits-ptr "!TRAITS_PTR!" --time-per-move !TIME_PER_MOVE! --threads !THREADS! --hash !HASH! --concurrency !CONCURRENCY! !SYZYGY_ARG! !SHASH_ARG! --log-file "!OUTPUT_DIR!\debug_flow_m.txt"
set "FLOW_RC=!errorlevel!"
if "!FLOW_RC!"=="3" (
    echo.
    echo [WARN] DATA NOT SUFFICIENT: not enough new games for a block ^(see the messages above^). The database is unchanged.
    pause
    exit /b 3
)
if "!FLOW_RC!"=="4" (
    echo.
    echo [ERROR] The new games would be annotated with an engine or settings different from the database: see the messages above.
    pause
    exit /b 4
)
if not "!FLOW_RC!"=="0" goto :FLOW_I_ERROR
goto :FLOW_I_OK

:: =========================================================
:: [14] SETUP FLUSSO N (CHESS SCHOOL ANNOTATOR)
:: =========================================================
:: Il database, il giocatore, la scuola, l'Elo e l'output li chiede il programma (--interactive-school):
:: cosi' i percorsi possono contenere ! e ^& senza essere alterati dalla delayed expansion. Qui il motore e i
:: processi. Solo 'eval' (analisi statica): nessun tempo per mossa.
:SETUP_FLOW_N
echo.
echo --------------------------------------------------
echo        FLOW N: CHESS SCHOOL ANNOTATOR
echo --------------------------------------------------
echo Writes, before each move of the player in a PGN database (annotated
echo or not, also by Flows A, C and D: their comments stay), the view of
echo his chess school (the .ont of Flows A/B): the part of the static
echo analysis of Alexander 10 that the school writes. No search, so no
echo time per move. Without the player or the school the database is
echo written as it is.
echo.
if not exist "!ENGINE_ALEXANDER!" (
    echo [WARN] Alexander not found at !ENGINE_ALEXANDER!
    set "ENGINE_IN="
    set /p "ENGINE_IN=Path to Alexander 10: "
    if not "!ENGINE_IN!"=="" set "ENGINE_ALEXANDER=!ENGINE_IN:"=!"
)
set "CONCURRENCY=4"
set "CONC_IN="
set /p "CONC_IN=Engine processes [Default: 4]: "
if not "!CONC_IN!"=="" set "CONCURRENCY=!CONC_IN!"

echo Starting Flow N, please wait...
!EXE_PATH! --flusso-n-school --interactive-school --engine-path "!ENGINE_ALEXANDER!" --concurrency !CONCURRENCY! --log-file "!OUTPUT_DIR!\debug_flow_n.txt"

goto :FINISH

:: =========================================================
:: [12] SETUP FLUSSO L (OFFLINE AVATAR CARD)
:: =========================================================
:: I percorsi sono chiesti dal programma (--interactive-card) e non dal batch: cosi' possono
:: contenere ! e ^& senza essere alterati dalla delayed expansion. Il flusso usa sempre i sorgenti
:: Python: un eseguibile compilato in precedenza non contiene assets\flow12.
:SETUP_FLOW_L
echo.
echo --------------------------------------------------
echo        FLOW L: OFFLINE AVATAR CARD
echo --------------------------------------------------
echo Adds the board to play against the avatar to the technical card
echo of Flows A/B: the card (.html) and the avatar (.avt) become one
echo standalone HTML, with the engine inside. Nothing is analyzed again.
echo The competitive profile of the card (its third tab, written by
echo Flows A/B) stays in it; for an older card, a profile next to it
echo becomes one more tab if it passes the check against its measures.
echo If the offline card already exists, you are asked before it is
echo overwritten.
echo Needs Python with python-chess. No engine is needed.
echo.
setlocal DisableDelayedExpansion
pushd "%~dp0"
echo Starting Flow L, please wait...
python main.py --flusso-l-card --interactive-card
set "FLOW_L_RC=%errorlevel%"
popd
echo.
if "%FLOW_L_RC%"=="0" (echo [OK] OPERATION COMPLETED SUCCESSFULLY.) else (echo [ERROR] Something went wrong. Exit Code: %FLOW_L_RC%)
pause
endlocal & exit /b %FLOW_L_RC%

:: =========================================================
:: [11] SETUP FLUSSO K (QUALITY GAMES DOWNLOADER)
:: =========================================================
:SETUP_FLOW_K
echo.
echo --------------------------------------------------
echo        FLOW K: QUALITY GAMES DOWNLOADER
echo --------------------------------------------------
echo Downloads from the web the most recent quality games of an Elo band:
echo both players with the Elo in the band (Beginner 0-1999, Intermediate
echo 2000-2199, Advanced 2200-2399, Expert 2400-3189), long time control,
echo over-the-board, real and not too short games, no duplicates.
echo Sources: the Lichess broadcasts (the monthly database, kept in
echo analysis_data\lichess_db, and the last days from the Lichess API) and
echo The Week in Chess (kept in analysis_data\twic). Only what is needed is
echo downloaded. The monthly database needs: pip install zstandard
echo No engine is needed.
echo.

set "PLAYER_ELO="
set /p "PLAYER_ELO=Elo (the games are taken from its band, e.g. 2450): "
if "!PLAYER_ELO!"=="" echo [ERROR] The Elo is needed.
if "!PLAYER_ELO!"=="" goto :FLOW_I_FAILED

set "GAMES_COUNT=100"
set "GAMES_COUNT_IN="
set /p "GAMES_COUNT_IN=Number of games, the most recent ones [Default: 100]: "
if not "!GAMES_COUNT_IN!"=="" set "GAMES_COUNT=!GAMES_COUNT_IN!"

echo.
echo Sources:
echo   [1] All: Lichess broadcasts + The Week in Chess
echo   [2] Lichess broadcasts only
echo   [3] The Week in Chess only
set "GAMES_SOURCES=lichess,twic"
set "SRC_CHOICE="
set /p "SRC_CHOICE=Sources [Default: 1]: "
if "!SRC_CHOICE!"=="2" set "GAMES_SOURCES=lichess"
if "!SRC_CHOICE!"=="3" set "GAMES_SOURCES=twic"

:: Il nome della fascia, per il file di default (come nel programma)
set "BAND=Expert"
if !PLAYER_ELO! LEQ 2399 set "BAND=Advanced"
if !PLAYER_ELO! LEQ 2199 set "BAND=Intermediate"
if !PLAYER_ELO! LEQ 1999 set "BAND=Beginner"
set "OUT_PGN=!OUTPUT_DIR!\Quality_Games_!BAND!.pgn"
set "OUT_PGN_IN="
set /p "OUT_PGN_IN=Games to write (.pgn) [Default: !OUT_PGN!]: "
if not "!OUT_PGN_IN!"=="" set "OUT_PGN=!OUT_PGN_IN!"
set "OUT_PGN=!OUT_PGN:"=!"

echo.
echo STARTING QUALITY GAMES DOWNLOADER...
echo Elo: !PLAYER_ELO! - band: !BAND! - games: !GAMES_COUNT! - sources: !GAMES_SOURCES!
echo The report is written next to the games, with the extension .txt
echo.

!EXE_PATH! --flusso-k-downloader --player-elo !PLAYER_ELO! --games-count !GAMES_COUNT! --games-sources !GAMES_SOURCES! --output-quality-pgn "!OUT_PGN!" --log-file "!OUTPUT_DIR!\debug_flow_k.txt"

goto :FINISH

:: =========================================================
:: [10] SETUP FLUSSO J (REPERTOIRE BUILDER)
:: =========================================================
:SETUP_FLOW_J
echo.
echo --------------------------------------------------
echo        FLOW J: REPERTOIRE BUILDER
echo --------------------------------------------------
echo Builds a Polyglot book (.bin) from a PGN database, with the
echo algorithm of ShashGui: for every position, the moves played,
echo weighted by frequency, wins, draws and Elo. Two kinds of book:
echo   - the repertoire of a player: his moves only (the input of Flow H)
echo   - the book of all the players: every move of every game, from
echo     one or more databases merged (type: all)
echo No engine is needed.
echo.

set "PLAYER_NAME="
set /p "PLAYER_NAME=Player name, as written in the PGN (e.g. Di Benedetto, Edoardo), or all for every player: "
if "!PLAYER_NAME!"=="" echo [ERROR] The player name, or all, is needed.
if "!PLAYER_NAME!"=="" goto :FLOW_I_FAILED
if /i "!PLAYER_NAME!"=="all" goto :SETUP_FLOW_J_ALL
set "CLEAN_NAME=!PLAYER_NAME: =_!"
set "CLEAN_NAME=!CLEAN_NAME:.=_!"
set "CLEAN_NAME=!CLEAN_NAME:,=_!"

echo.
echo PGN database with the player's games:
echo   - a path, or a file name in analysis_data
echo   - Enter: analysis_data\Name-Surname.pgn, the player's database of Flow I
echo   (the good games of Flow I are in !OUTPUT_DIR!\Good_Games_!CLEAN_NAME!.pgn)
set "GAMES_DB="
set /p "GAMES_DB=Database [Enter = default]: "
if defined GAMES_DB set "GAMES_DB=!GAMES_DB:"=!"
set "DB_ARG="
if defined GAMES_DB set "DB_ARG=--games-db "!GAMES_DB!""

:: Due repertori dello stesso giocatore (prima e dopo l'apprendimento) vanno scritti con nomi diversi
set "OUT_BIN=!OUTPUT_DIR!\Repertoire_!CLEAN_NAME!.bin"
set "OUT_BIN_IN="
set /p "OUT_BIN_IN=Repertoire to write (.bin) [Default: !OUT_BIN!]: "
if not "!OUT_BIN_IN!"=="" set "OUT_BIN=!OUT_BIN_IN!"
set "OUT_BIN=!OUT_BIN:"=!"

echo.
echo STARTING REPERTOIRE BUILDER...
echo Player: !PLAYER_NAME!
echo.

!EXE_PATH! --flusso-j-builder --player-name "!PLAYER_NAME!" !DB_ARG! --output-bin "!OUT_BIN!" --log-file "!OUTPUT_DIR!\debug_flow_j.txt"

goto :FINISH

:: Libro di tutti i giocatori: le partite di uno o piu' database fuse insieme
:SETUP_FLOW_J_ALL
echo.
echo PGN databases to merge: paths, or file names in analysis_data,
echo separated by ; (e.g. all.pgn;twic_2025.pgn). The same game found
echo twice counts once; Chess960 and variant games are left out.
set "DEFAULT_DB="
for %%f in (analysis_data\*.pgn) do (
    if not defined DEFAULT_DB set "DEFAULT_DB=%%f"
)
if not defined DEFAULT_DB set "DEFAULT_DB=analysis_data\all.pgn"
set "GAMES_DB="
set /p "GAMES_DB=Databases [Default: !DEFAULT_DB!]: "
if not defined GAMES_DB set "GAMES_DB=!DEFAULT_DB!"
set "GAMES_DB=!GAMES_DB:"=!"

:: Con un database grande le mosse giocate una volta sola gonfiano il libro
set "MIN_GAMES=1"
set "MIN_GAMES_IN="
set /p "MIN_GAMES_IN=Keep only the moves played at least N times [Default: 1 = all]: "
if not "!MIN_GAMES_IN!"=="" set "MIN_GAMES=!MIN_GAMES_IN!"

set "MAX_PLY_ARG="
set "MAX_PLY_IN="
set /p "MAX_PLY_IN=Book depth in plies [Enter = the whole game]: "
if not "!MAX_PLY_IN!"=="" set "MAX_PLY_ARG=--book-max-ply !MAX_PLY_IN!"

set "OUT_BIN=!OUTPUT_DIR!\Book_All_Players.bin"
set "OUT_BIN_IN="
set /p "OUT_BIN_IN=Book to write (.bin) [Default: !OUT_BIN!]: "
if not "!OUT_BIN_IN!"=="" set "OUT_BIN=!OUT_BIN_IN!"
set "OUT_BIN=!OUT_BIN:"=!"

echo.
echo STARTING BOOK BUILDER (ALL THE PLAYERS)...
echo Databases: !GAMES_DB!
echo.

!EXE_PATH! --flusso-j-builder --all-players --games-db "!GAMES_DB!" --book-min-games !MIN_GAMES! !MAX_PLY_ARG! --output-bin "!OUT_BIN!" --log-file "!OUTPUT_DIR!\debug_flow_j.txt"

goto :FINISH

:: =========================================================
:: [9] SETUP FLUSSO I (GOOD GAMES COLLECTOR)
:: =========================================================
:SETUP_FLOW_I
echo.
echo --------------------------------------------------
echo        FLOW I: GOOD GAMES COLLECTOR
echo --------------------------------------------------
echo Takes the games of a player since he reached the nominal Elo
echo of his band (Intermediate 2000, Advanced 2200, Expert 2400;
echo Beginner: all the games) and keeps the good games only:
echo long time control, real and not too short games, opponents
echo worth the game. At least 40 good games are needed.
echo No engine is needed.
echo.

set "PLAYER_NAME="
set /p "PLAYER_NAME=Player name, as written in the PGN (e.g. Di Benedetto, Edoardo): "
if "!PLAYER_NAME!"=="" echo [ERROR] The player name is needed.
if "!PLAYER_NAME!"=="" goto :FLOW_I_FAILED
set "CLEAN_NAME=!PLAYER_NAME: =_!"
set "CLEAN_NAME=!CLEAN_NAME:.=_!"
set "CLEAN_NAME=!CLEAN_NAME:,=_!"

set "PLAYER_ELO="
set /p "PLAYER_ELO=Player Elo: "
if "!PLAYER_ELO!"=="" echo [ERROR] The player Elo is needed.
if "!PLAYER_ELO!"=="" goto :FLOW_I_FAILED

echo.
echo PGN database with the player's games:
echo   - a path, or a file name in analysis_data
echo   - Enter: analysis_data\Name-Surname.pgn if it exists, otherwise download online
echo   - online: download the games again
set "GAMES_DB="
set /p "GAMES_DB=Database [Enter = default]: "
if defined GAMES_DB set "GAMES_DB=!GAMES_DB:"=!"
set "DB_ARG="
if defined GAMES_DB set "DB_ARG=--games-db "!GAMES_DB!""
if /i "!GAMES_DB!"=="online" set "DB_ARG=--games-online"

:: Le fonti online servono solo se le partite vengono scaricate (nessun database indicato)
set "SOURCES_ARG="
if defined GAMES_DB if /i not "!GAMES_DB!"=="online" goto :FLOW_I_START
echo.
echo Online sources, used only if the games are downloaded:
echo   [1] Lichess broadcasts: quick, the last few years
echo   [2] Lichess + The Week in Chess: every weekly issue of TWIC, kept in analysis_data\twic.
echo       The first time it downloads them all, one a second: about an hour and 1.5 GB.
echo       Later only the new issues are downloaded, and the folder serves for every player.
echo   [3] Chess.com only: the games of the player's account on Chess.com
set "SRC_CHOICE="
set /p "SRC_CHOICE=Sources [Default: 1]: "
if "!SRC_CHOICE!"=="2" set "SOURCES_ARG=--games-sources lichess,twic"
if "!SRC_CHOICE!"=="3" set "SOURCES_ARG=--games-sources chesscom"

:: Chess.com: l'account del giocatore (con le fonti 1 e 2 le sue partite si aggiungono, se c'e')
echo.
echo Chess.com account of the player: only its rated games with a long time control are taken;
echo bullet, blitz, rapid and daily games are left out. Their Elo is the Chess.com rating.
set "CHESSCOM_USER="
set "CHESSCOM_PROMPT=Chess.com account [Enter = none]: "
if "!SRC_CHOICE!"=="3" set "CHESSCOM_PROMPT=Chess.com account: "
set /p "CHESSCOM_USER=!CHESSCOM_PROMPT!"
if defined CHESSCOM_USER set "CHESSCOM_USER=!CHESSCOM_USER:"=!"
if defined CHESSCOM_USER set "SOURCES_ARG=!SOURCES_ARG! --chesscom-user "!CHESSCOM_USER!""
if "!SRC_CHOICE!"=="3" if not defined CHESSCOM_USER echo [ERROR] Chess.com needs the player's account.
if "!SRC_CHOICE!"=="3" if not defined CHESSCOM_USER goto :FLOW_I_FAILED

:: Su Chess.com le partite lunghe sono poche: la soglia del tempo lungo si puo' abbassare
if not defined CHESSCOM_USER goto :FLOW_I_START
echo.
echo Chess.com: almost all the games there are bullet, blitz or rapid. The good games need a long
echo time control: minimum minutes for each player over 60 moves, for all the games of this run.
echo   Enter = 60 (the FIDE standard play); 10 = the rapid games too.
set "MIN_MINUTES="
set /p "MIN_MINUTES=Minimum minutes [Default: 60]: "
if defined MIN_MINUTES set "SOURCES_ARG=!SOURCES_ARG! --min-game-minutes !MIN_MINUTES!"

:FLOW_I_START

echo.
echo STARTING GOOD GAMES COLLECTOR...
echo Player: !PLAYER_NAME! (Elo !PLAYER_ELO!)
echo.

set "GOOD_PGN=!OUTPUT_DIR!\Good_Games_!CLEAN_NAME!.pgn"
!EXE_PATH! --flusso-i-collector --player-name "!PLAYER_NAME!" --player-elo !PLAYER_ELO! !DB_ARG! !SOURCES_ARG! --output-good-pgn "!GOOD_PGN!" --output-good-report "!OUTPUT_DIR!\Good_Games_!CLEAN_NAME!.txt" --log-file "!OUTPUT_DIR!\debug_flow_i.txt"
set "FLOW_RC=!errorlevel!"

:: 3 non e' un guasto: le partite buone sono meno di quelle che servono
if "!FLOW_RC!"=="3" goto :FLOW_I_NOT_SUFFICIENT
if not "!FLOW_RC!"=="0" goto :FLOW_I_ERROR

:: Le partite buone sono l'input del Flusso A, che legge analysis_data\all.pgn
echo.
set "USE_FOR_A="
set /p "USE_FOR_A=Copy the good games to analysis_data\all.pgn, the default database of Flow A? Flow A also lists them directly. [y/N]: "
if /i not "!USE_FOR_A!"=="y" goto :FLOW_I_OK
set "HAD_ALL="
if exist "analysis_data\all.pgn" set "HAD_ALL=1"
if defined HAD_ALL copy /y "analysis_data\all.pgn" "analysis_data\all.pgn.bak" >nul
if defined HAD_ALL echo The previous all.pgn is kept as analysis_data\all.pgn.bak
copy /y "!GOOD_PGN!" "analysis_data\all.pgn" >nul
echo Copied to analysis_data\all.pgn. In Flow A use the same player name: !PLAYER_NAME!
echo To keep the annotated games and update card and avatar block by block, use Flow 13 with !GOOD_PGN!

:FLOW_I_OK
echo.
echo [OK] OPERATION COMPLETED SUCCESSFULLY.
pause
exit /b 0

:FLOW_I_NOT_SUFFICIENT
echo.
echo [WARN] DATA NOT SUFFICIENT: not enough good games to build an avatar. See the messages above and the report.
pause
exit /b 3

:FLOW_I_ERROR
echo.
echo [ERROR] Something went wrong. Exit Code: !FLOW_RC!
pause
exit /b !FLOW_RC!

:FLOW_I_FAILED
pause
exit /b 1

:: =========================================================
:: [8] SETUP FLUSSO H (REPERTOIRE ADVISOR)
:: =========================================================
:SETUP_FLOW_H
echo.
echo --------------------------------------------------
echo        FLOW H: REPERTOIRE ADVISOR
echo --------------------------------------------------
echo Compares the original repertoire with the reinforced one and
echo writes the differences as advice for the player: an HTML page
echo for him, a text report and a PGN tree (opening and early
echo middlegame, by Shashin zones).
echo No engine and no hashkeygenerator are needed.
echo.

set "BOOK_ORIG=analysis_data\bookOrig.bin"
set /p "BOOK_ORIG_IN=Original book (.bin) [Default: !BOOK_ORIG!]: "
if not "!BOOK_ORIG_IN!"=="" set "BOOK_ORIG=!BOOK_ORIG_IN!"
set "BOOK_ORIG=!BOOK_ORIG:"=!"

set "BOOK_NEW=analysis_data\bookTotalRL.bin"
set /p "BOOK_NEW_IN=Reinforced book (.bin) [Default: !BOOK_NEW!]: "
if not "!BOOK_NEW_IN!"=="" set "BOOK_NEW=!BOOK_NEW_IN!"
set "BOOK_NEW=!BOOK_NEW:"=!"

:: Nome del giocatore: obbligatorio (i consigli sono scritti per lui: titoli e nomi dei file)
set "PLAYER_NAME="
set /p "PLAYER_NAME=Player name (e.g. Surname, Name): "
if "!PLAYER_NAME!"=="" echo [ERROR] The player's name is needed.
if "!PLAYER_NAME!"=="" goto :FLOW_I_FAILED
set "NAME_ARG=--player-name "!PLAYER_NAME!""
set "CLEAN_NAME=!PLAYER_NAME: =_!"
set "CLEAN_NAME=!CLEAN_NAME:.=_!"
set "CLEAN_NAME=!CLEAN_NAME:,=_!"

:: Nome dell'avversario: facoltativo (repertorio preparato contro un avversario specifico)
set "OPPONENT_NAME="
set /p "OPPONENT_NAME=Opponent name (optional, for a repertoire against a specific opponent): "
set "OPPONENT_ARG="
set "CLEAN_OPP="
if not "!OPPONENT_NAME!"=="" set "OPPONENT_ARG=--opponent-name "!OPPONENT_NAME!""
if not "!OPPONENT_NAME!"=="" set "CLEAN_OPP=!OPPONENT_NAME: =_!"
if not "!OPPONENT_NAME!"=="" set "CLEAN_OPP=!CLEAN_OPP:.=_!"
if not "!OPPONENT_NAME!"=="" set "CLEAN_OPP=!CLEAN_OPP:,=_!"
if not "!OPPONENT_NAME!"=="" set "CLEAN_NAME=!CLEAN_NAME!_vs_!CLEAN_OPP!"

echo.
echo STARTING REPERTOIRE ADVISOR...
echo Original book:   "!BOOK_ORIG!"
echo Reinforced book: "!BOOK_NEW!"
echo Scope:           opening and early middlegame
echo.

!EXE_PATH! --flusso-h-advisor --book-orig "!BOOK_ORIG!" --book-new "!BOOK_NEW!" !NAME_ARG! !OPPONENT_ARG! --output-advice-html "!OUTPUT_DIR!\Repertoire_Advice_!CLEAN_NAME!.html" --output-advice-txt "!OUTPUT_DIR!\Repertoire_Advice_!CLEAN_NAME!.txt" --output-advice-pgn "!OUTPUT_DIR!\Repertoire_Advice_!CLEAN_NAME!.pgn" --log-file "!OUTPUT_DIR!\debug_flow_h.txt"

goto :FINISH

:: =========================================================
:: [7] SETUP FLUSSO G (AVATAR ENGINE GENERATOR)
:: =========================================================
:SETUP_FLOW_G
echo.
echo --------------------------------------------------
echo        FLOW G: AVATAR ENGINE GENERATOR
echo --------------------------------------------------
echo Builds ONE executable: architecture x86-64-universal (runs on every 64-bit processor, with its best instructions).
echo No GoldDigger variant, no 32-bit build.

set /p "PLAYER_NAME=Enter TARGET PLAYER Name: "

set "DEFAULT_AVT="
for %%f in (output\*.avt) do (
    if not defined DEFAULT_AVT set "DEFAULT_AVT=%%f"
)

set /p "AVT_IN=Input Avatar File (.avt) [Default: !DEFAULT_AVT!]: "
if "!AVT_IN!"=="" (
    set "INPUT_AVT=!DEFAULT_AVT!"
) else (
    set "INPUT_AVT=!AVT_IN!"
)
set "INPUT_AVT=!INPUT_AVT:"=!"

:: the chess school of the player (Alexander 10): school_<name>.ont next to the avatar (Flows A/B)
set "AVT_STEM="
set "AVT_DIR="
for %%A in ("!INPUT_AVT!") do (
    set "AVT_STEM=%%~nA"
    set "AVT_DIR=%%~dpA"
)
if /i "!AVT_STEM:~0,7!"=="avatar_" set "AVT_STEM=!AVT_STEM:~7!"
set "DEFAULT_SCHOOL=!AVT_DIR!school_!AVT_STEM!.ont"
if not exist "!DEFAULT_SCHOOL!" set "DEFAULT_SCHOOL=none"
set "SCHOOL_IN="
set /p "SCHOOL_IN=Chess school of the player (.ont, none = base ontology) [Default: !DEFAULT_SCHOOL!]: "
if "!SCHOOL_IN!"=="" (
    set "INPUT_SCHOOL=!DEFAULT_SCHOOL!"
) else (
    set "INPUT_SCHOOL=!SCHOOL_IN!"
)
set "INPUT_SCHOOL=!INPUT_SCHOOL:"=!"

set /p "PLAYER_ELO=Enter target ELO for the Engine (e.g. 1800): "
if "!PLAYER_ELO!"=="" set "PLAYER_ELO=1600"

set /p "ALEX_REPO=Enter path to Alexander Repository: "
set "ALEX_REPO=!ALEX_REPO:"=!"

echo.
echo STARTING AVATAR ENGINE GENERATOR...
echo Avatar File:     "!INPUT_AVT!"
echo Chess School:    "!INPUT_SCHOOL!"
echo Alexander Repo:  "!ALEX_REPO!"
echo Player Name:     "!PLAYER_NAME!"
echo Target ELO:      !PLAYER_ELO!
echo Build:           x86-64-universal only
echo.

set "AVT_BASE="
for %%A in ("!INPUT_AVT!") do set "AVT_BASE=%%~nA"

!EXE_PATH! --flusso-g-generator --input-avt "!INPUT_AVT!" --input-school "!INPUT_SCHOOL!" --alexander-repo "!ALEX_REPO!" --player-name "!PLAYER_NAME!" --player-elo !PLAYER_ELO!
if not errorlevel 1 echo Executable:      "!ALEX_REPO!\src\!AVT_BASE!-universal.exe"

goto :FINISH

:: =========================================================
:: [6] SETUP FLUSSO F (EXPERIENCE IMPROVER BATCH)
:: =========================================================
:SETUP_FLOW_F
echo.
echo --------------------------------------------------
echo        FLOW F: EXPERIENCE IMPROVER BATCH
echo --------------------------------------------------

:: 1. Selezione PGN (Interattiva)
set "DEFAULT_PGN="
for %%f in (analysis_data\*.pgn) do (
    if not defined DEFAULT_PGN set "DEFAULT_PGN=%%f"
)
if not defined DEFAULT_PGN set "DEFAULT_PGN=analysis_data\all.pgn"

set /p "PGN_IN=Input PGN [Default: !DEFAULT_PGN!]: "
if "!PGN_IN!"=="" (
    set "PGN_FILE=!DEFAULT_PGN!"
) else (
    set "PGN_FILE=!PGN_IN!"
)
set "PGN_FILE=!PGN_FILE:"=!"

:: 2. Selezione file Experience (.exp)
set "DEFAULT_EXP=analysis_data\experience.exp"
set /p "EXP_IN=Input Experience (.exp) [Default: !DEFAULT_EXP!]: "
if "!EXP_IN!"=="" (
    set "INPUT_EXP=!DEFAULT_EXP!"
) else (
    set "INPUT_EXP=!EXP_IN!"
)
set "INPUT_EXP=!INPUT_EXP:"=!"

:: 3. Selezione eseguibile Hashkeygenerator
if not exist "!HASHKEY_GENERATOR!" (
    echo [WARN] hashkeygenerator.exe not found at !HASHKEY_GENERATOR!
    set /p "HASHKEY_GENERATOR=Enter path to hashkeygenerator executable: "
    set "HASHKEY_GENERATOR=!HASHKEY_GENERATOR:"=!"
)

:: 4. Filtro Sorgente Tratti (H o NN)
set "SOURCE_FILTER=H"
set /p "SRC_IN=Source Filter (H for Human, NN for Neural) [Default: H]: "
if /i "!SRC_IN!"=="NN" set "SOURCE_FILTER=NN"

set "OUT_EXP=!OUTPUT_DIR!\improved_experience.exp"
set /p "OUT_EXP_IN=Output Experience file [Default: !OUT_EXP!]: "
if not "!OUT_EXP_IN!"=="" set "OUT_EXP=!OUT_EXP_IN!"

set "CONCURRENCY=4"
set /p "CONC_IN=Concurrency [Default: 4]: "
if not "!CONC_IN!"=="" set "CONCURRENCY=!CONC_IN!"

echo.
echo STARTING EXPERIENCE IMPROVER BATCH...
echo Input PGN:       "!PGN_FILE!"
echo Input EXP:       "!INPUT_EXP!"
echo Output EXP:      "!OUT_EXP!"
echo Hashkey Gen:     "!HASHKEY_GENERATOR!"
echo Traits DB:       "!TRAITS_PTR!"
echo Source Filter:   !SOURCE_FILTER!
echo.

!EXE_PATH! "!PGN_FILE!" --flusso-f-batch --input-exp "!INPUT_EXP!" --output-exp "!OUT_EXP!" --hashkey-generator "!HASHKEY_GENERATOR!" --traits-ptr "!TRAITS_PTR!" --source-filter !SOURCE_FILTER! --concurrency !CONCURRENCY!

goto :FINISH

:: =========================================================
:: [5] SETUP FLUSSO E (DB IMPROVER BATCH)
:: =========================================================
:SETUP_FLOW_E
echo.
echo --------------------------------------------------
echo        FLOW E: DB IMPROVER BATCH
echo --------------------------------------------------
echo Cuts every game (at the ply limit, or when the endgame starts),
echo evaluates the last position and rewrites the result.
echo The result is the one of the Win Probability of White there:
echo 50%% (Capablanca zone) is a draw, above 50%% White wins, below
echo 50%% Black wins. Checkmate, stalemate and repetition come first.
echo The Elo then follows the new results: the games are taken in
echo order of date, from the oldest one, and the points that the
echo changed results give or take are carried into the Elo of the
echo games that follow: of one player (his name) or of both players
echo of every game (both), game after game.
echo In a match between engines (ShashGui, Cute Chess) the Elo is
echo the label of the GUI: it is computed again from all the results.
echo The Elo report is written next to the output PGN.
echo.

:: 1. Selezione PGN (Interattiva)
set "DEFAULT_PGN="
for %%f in (analysis_data\*.pgn) do (
    if not defined DEFAULT_PGN set "DEFAULT_PGN=%%f"
)
if not defined DEFAULT_PGN set "DEFAULT_PGN=analysis_data\all.pgn"

set /p "PGN_IN=Input PGN [Default: !DEFAULT_PGN!]: "
if "!PGN_IN!"=="" (
    set "PGN_FILE=!DEFAULT_PGN!"
) else (
    set "PGN_FILE=!PGN_IN!"
)
set "PGN_FILE=!PGN_FILE:"=!"

:: Controllo Motore ShashChess
if not exist "!ENGINE_SHASHCHESS!" (
    echo [WARN] ShashChess engine not found!
    set /p "ENGINE_SHASHCHESS=Enter path to ShashChess engine: "
    set "ENGINE_SHASHCHESS=!ENGINE_SHASHCHESS:"=!"
)
set "ENGINE_PATH=!ENGINE_SHASHCHESS!"

set "OUT_FILE=!OUTPUT_DIR!\improved_database.pgn"
set /p "OUT_IN=Output PGN [Default: !OUT_FILE!]: "
if not "!OUT_IN!"=="" set "OUT_FILE=!OUT_IN!"
set "OUT_FILE=!OUT_FILE:"=!"

set "MAX_PLY=60"
set /p "PLY_IN=Max Ply limit (e.g. 60) [Default: 60]: "
if not "!PLY_IN!"=="" set "MAX_PLY=!PLY_IN!"

set "CONCURRENCY=4"
set /p "CONC_IN=Concurrency [Default: 4]: "
if not "!CONC_IN!"=="" set "CONCURRENCY=!CONC_IN!"

set "THREADS=1"
set /p "THREADS_IN=Engine Threads [Default: 1]: "
if not "!THREADS_IN!"=="" set "THREADS=!THREADS_IN!"

set "HASH=128"
set /p "HASH_IN=Hash Size MB [Default: 128]: "
if not "!HASH_IN!"=="" set "HASH=!HASH_IN!"

:: Syzygy Path (Opzionale)
set "SYZYGY_ARG="
set /p "SYZYGY=Syzygy Path (Empty to skip): "
if not "!SYZYGY!"=="" set "SYZYGY_ARG=--syzygy-path "!SYZYGY!""

:: Di chi si aggiorna l'Elo (--player-name): il nome di un giocatore (solo il suo Elo), both
:: (entrambi i giocatori di ogni partita, partita dopo partita) oppure Invio (scelta automatica)
echo.
echo Whose Elo is updated after the adjudication:
echo   - a player's name, as written in the PGN: his Elo only (the opponents keep the Elo of the PGN)
echo   - both: the Elo of both players of every game, game after game
echo   - Enter: automatic (the player of the database, if there is one; otherwise every player)
set "ELO_PLAYER="
set /p "ELO_PLAYER=Player name, or both [Enter = automatic]: "
if defined ELO_PLAYER set "ELO_PLAYER=!ELO_PLAYER:"=!"
set "ELO_PLAYER_ARG="
set "ELO_WHO=automatic"
if defined ELO_PLAYER set "ELO_PLAYER_ARG=--player-name "!ELO_PLAYER!""
if defined ELO_PLAYER set "ELO_WHO=!ELO_PLAYER! (his Elo only)"
if /i "!ELO_PLAYER!"=="both" set "ELO_WHO=both players of every game"

:: Il rapporto dell'aggiornamento Elo sta accanto al PGN in uscita: nome senza estensione + _elo.txt
set "ELO_REPORT="
for %%G in ("!OUT_FILE!") do set "ELO_REPORT=%%~dpnG_elo.txt"

echo.
echo STARTING DB IMPROVER BATCH...
echo Input: "!PGN_FILE!"
echo Output: "!OUT_FILE!"
echo Elo report: "!ELO_REPORT!"
echo Elo of: !ELO_WHO!
echo Engine: "!ENGINE_PATH!"
echo.

!EXE_PATH! "!PGN_FILE!" --flusso-e-batch --engine-path "!ENGINE_PATH!" --output-pgn "!OUT_FILE!" --max-ply !MAX_PLY! --concurrency !CONCURRENCY! --threads !THREADS! --hash !HASH! !SYZYGY_ARG! !ELO_PLAYER_ARG!

goto :FINISH


:: =========================================================
:: [4] SETUP FLUSSO D (CORRECTIVE COACH)
:: =========================================================
:SETUP_FLOW_D
echo.
echo --------------------------------------------------
echo        FLOW D: NN STORY ANALYZED
echo --------------------------------------------------
echo Requirements: 
echo  1. ShashChess Engine (NNUE)
echo  2. Internet Connection (ChessDB)
echo  3. traits.ptr (Positional Traits SQLite DB)
echo.
:: Selezione PGN (Standard)
if not exist "!PGN_FILE!" (
    set "FOUND="
    for %%f in (analysis_data\*.pgn) do (
        if not defined FOUND set "PGN_FILE=%%f" & set "FOUND=1"
    )
    if not defined FOUND (
        echo [ERROR] No PGN found in analysis_data!
        set /p "PGN_FILE=Enter manual path: "
        set "PGN_FILE=!PGN_FILE:"=!"
    )
)

:: Controllo Motore ShashChess
if not exist "!ENGINE_SHASHCHESS!" (
    echo [WARN] ShashChess not found at !ENGINE_SHASHCHESS!
    set /p "ENGINE_SHASHCHESS=Enter path to ShashChess executable: "
    set "ENGINE_SHASHCHESS=!ENGINE_SHASHCHESS:"=!"
)

:: Controllo Traits (.ptr)
if not exist "!TRAITS_PTR!" (
    echo [WARN] traits.ptr not found at !TRAITS_PTR!
)

:: Configurazione Specifica D
set "CONCURRENCY=4"
set /p "CONC_IN=Concurrency [Default: 4]: "
if not "!CONC_IN!"=="" set "CONCURRENCY=!CONC_IN!"

:: Parametro Tempo per Mossa
set "TIME_PER_MOVE=1000"
set /p "TIME_IN=Time per move (ms) [Default: 1000]: "
if not "!TIME_IN!"=="" set "TIME_PER_MOVE=!TIME_IN!"

set "THREADS=1"
set /p "THREADS=Engine Threads [Default: 1]: "

set "HASH=128"
set /p "HASH=Hash Size MB [Default: 128]: "

set "SYZYGY_ARG="
set /p "SYZYGY=Syzygy Path (Empty to skip): "
if not "!SYZYGY!"=="" set "SYZYGY_ARG=--syzygy-path "!SYZYGY!""

set "OUT_FILE=!OUTPUT_DIR!\corrective_coach.pgn"
set "LOG_FILE=!OUTPUT_DIR!\debug_flow_d.txt"

echo.
echo STARTING CORRECTIVE COACHING...
echo Input: "!PGN_FILE!"
echo Engine: "!ENGINE_SHASHCHESS!"
echo Traits: "!TRAITS_PTR!"
echo Time: !TIME_PER_MOVE! ms
echo.

:: Esecuzione D
!EXE_PATH! "!PGN_FILE!" --only-flow-d-strategy --engine-path "!ENGINE_SHASHCHESS!" ^
--concurrency !CONCURRENCY! --time-per-move !TIME_PER_MOVE! --output-detailed-pgn "!OUT_FILE!" ^
--traits-ptr "!TRAITS_PTR!" --threads !THREADS! --hash !HASH! !SYZYGY_ARG! --log-file "!LOG_FILE!" ^
--verbose

goto :FINISH


:: =========================================================
:: [1, 3] SETUP FLUSSO STANDARD (A / C)
:: =========================================================
:SETUP_STANDARD
:: Scelta del database delle partite: i PGN di analysis_data e le partite buone del Flusso I
set "DB_TITLE=GAMES DATABASE"
set "DB_DEFAULT=!PGN_FILE!"
set "DB_COUNT=0"
for %%F in ("analysis_data\*.pgn" "%OUTPUT_DIR%\Good_Games_*.pgn") do (
    set /a DB_COUNT+=1
    set "DB_!DB_COUNT!=%%~F"
)
call :CHOOSE_DATABASE

:: Controllo Motore Alexander
if not exist "!ENGINE_ALEXANDER!" (
    echo [WARN] Alexander engine not found!
    set /p "ENGINE_ALEXANDER=Enter path to engine: "
    set "ENGINE_ALEXANDER=!ENGINE_ALEXANDER:"=!"
)
set "ENGINE_PATH=!ENGINE_ALEXANDER!"

:: Configurazione Avanzata A/C
echo.
echo --------------------------------------------------
echo              ADVANCED SETTINGS
echo --------------------------------------------------
set "TIME_PER_MOVE=2000"
set /p "TIME_IN=Time per move (ms) [Default: 2000]: "
if not "!TIME_IN!"=="" set "TIME_PER_MOVE=!TIME_IN!"
set "THREADS=2"
set /p "THREADS_IN=Engine Threads [Default: 2]: "
if not "!THREADS_IN!"=="" set "THREADS=!THREADS_IN!"
set "HASH=128"
set /p "HASH_IN=Hash Size (MB) [Default: 128]: "
if not "!HASH_IN!"=="" set "HASH=!HASH_IN!"
set "CONCURRENCY=4"
if "!ANALYSIS_MODE!"=="3" set "CONCURRENCY=20"
set /p "CONC_IN=Concurrency (Processes) [Default: !CONCURRENCY!]: "
if not "!CONC_IN!"=="" set "CONCURRENCY=!CONC_IN!"
set "SYZYGY_ARG="
set /p "SYZYGY_PATH=Syzygy Path (optional, empty to skip): "
if not "!SYZYGY_PATH!"=="" set "SYZYGY_ARG=--syzygy-path "!SYZYGY_PATH!""

set "VARIETY=Off"
set "LICHESS_ARG="
set "TIME_AN_ARG="
if "!ANALYSIS_MODE!"=="3" (
    set "LICHESS_ARG=--include-lichess"
    set "TIME_AN_ARG=--enable-time-analysis"
)

goto :PLAYER_PARAMS


:: =========================================================
:: [2] SETUP FLUSSO B (REPORT ONLY)
:: =========================================================
:SETUP_FLOW_B
:: Scelta del database annotato: i PGN prodotti dal Flusso A (nome_annotated_giocatore.pgn),
:: dal piu' recente. In output finiscono anche i PGN degli altri flussi: si usano solo se
:: non ce n'e' nessuno annotato.
set "DB_TITLE=ANNOTATED GAMES DATABASE (output of Flow A, newest first)"
set "DB_COUNT=0"
for /f "delims=" %%F in ('dir /b /o-d "%OUTPUT_DIR%\*_annotated_*.pgn" 2^>nul') do (
    set /a DB_COUNT+=1
    set "DB_!DB_COUNT!=%OUTPUT_DIR%\%%F"
)
if "!DB_COUNT!"=="0" for /f "delims=" %%F in ('dir /b /o-d "%OUTPUT_DIR%\*.pgn" 2^>nul') do (
    set /a DB_COUNT+=1
    set "DB_!DB_COUNT!=%OUTPUT_DIR%\%%F"
)
set "DB_DEFAULT="
if not "!DB_COUNT!"=="0" set "DB_DEFAULT=!DB_1!"
call :CHOOSE_DATABASE

:: Il profilo degli errori dell'avatar fa giocare Alexander con l'avatar: serve il motore
if not exist "!ENGINE_ALEXANDER!" (
    echo [WARN] Alexander engine not found!
    set /p "ENGINE_ALEXANDER=Enter path to engine: "
    set "ENGINE_ALEXANDER=!ENGINE_ALEXANDER:"=!"
)
set "ENGINE_PATH=!ENGINE_ALEXANDER!"
set "CONCURRENCY=4"
set "CONC_IN="
set /p "CONC_IN=Concurrency (Processes) [Default: !CONCURRENCY!]: "
if not "!CONC_IN!"=="" set "CONCURRENCY=!CONC_IN!"
:: Tempo per mossa del Flusso A: il profilo degli errori fa giocare l'avatar a quel tempo. Le partite
:: annotate dalle versioni recenti lo scrivono nell'intestazione AnnotatorProfile e vale quello: questo
:: serve solo per un PGN annotato da una versione che non lo scriveva.
set "TIME_PER_MOVE=2000"
set "TIME_IN="
set /p "TIME_IN=Time per move used by Flow A (ms), only for a PGN that does not record it [Default: 2000]: "
if not "!TIME_IN!"=="" set "TIME_PER_MOVE=!TIME_IN!"
set "ENGINE_ARG=--concurrency !CONCURRENCY! --time-per-move !TIME_PER_MOVE!"
echo Use the same ELO given to Flow A: the engine is set on the player's Elo.

:: Seconda fotografia per l'avatar (campo ACA del PGN annotato): serve ai PGN annotati da una
:: versione precedente del Flusso A. Usa solo la valutazione statica del motore (nessuna ricerca):
:: il Flusso A non va rilanciato. Il PGN precedente resta come nome.pgn.bak.
set "SNAPSHOT_ARG="
set "SNAP_IN="
set /p "SNAP_IN=Add the after-move snapshot? (only for a PGN annotated by an older version; static evaluation only) [y/N]: "
if /i "!SNAP_IN!"=="y" set "SNAPSHOT_ARG=--add-after-snapshot"
if /i "!SNAP_IN!"=="yes" set "SNAPSHOT_ARG=--add-after-snapshot"

:: Tempi di riflessione ([%%clk] / [%%emt]) per il terzo tab della scheda, la gestione del tempo:
:: il Flusso A li conserva nel PGN annotato, un PGN annotato da una versione precedente li ha
:: persi. Si ricopiano dal PGN originale (nessun motore, pochi secondi); il PGN annotato viene
:: riscritto e il precedente resta come nome.pgn.bak.
set "CLOCKS_ARG="
set "CLOCKS_IN="
set /p "CLOCKS_IN=Original PGN to copy the clock times from (only for a PGN annotated by an older version; Enter = skip): "
if not "!CLOCKS_IN!"=="" set "CLOCKS_IN=!CLOCKS_IN:"=!"
if not "!CLOCKS_IN!"=="" (
    if exist "!CLOCKS_IN!" (
        set "CLOCKS_ARG=--clocks-from "!CLOCKS_IN!""
    ) else (
        echo [WARN] "!CLOCKS_IN!" not found: the clock times are not copied.
    )
)
goto :PLAYER_PARAMS


:: =========================================================
:: PARAMETRI GIOCATORE & ESECUZIONE (A / B / C)
:: =========================================================
:PLAYER_PARAMS
echo.
echo --------------------------------------------------
set /p "PLAYER_ELO=Enter ELO (default 1600): "
if "!PLAYER_ELO!"=="" set "PLAYER_ELO=1600"

:: Trace dei motori delle posizioni da studiare (scheda tecnica, Flussi A e B): l'output del
:: comando 'eval' di Alexander per tutti; per la scuola Expert (Elo 2400 e oltre) anche ShashChess.
set "SHASH_ARG="
if "!ANALYSIS_MODE!"=="3" goto :PLAYER_PARAMS_EXAMPLES
if !PLAYER_ELO! LSS 2400 goto :PLAYER_PARAMS_EXAMPLES
if not exist "!ENGINE_SHASHCHESS!" (
    echo [INFO] Expert school: ShashChess gives the second engine trace of the positions to study.
    set "SHASH_IN="
    set /p "SHASH_IN=Path to ShashChess [Enter = only Alexander's trace]: "
    if not "!SHASH_IN!"=="" set "ENGINE_SHASHCHESS=!SHASH_IN:"=!"
)
if exist "!ENGINE_SHASHCHESS!" (
    set "SHASH_ARG=--shashchess-path "!ENGINE_SHASHCHESS!""
    echo [INFO] Engine traces: Alexander and ShashChess ^(!ENGINE_SHASHCHESS!^).
) else (
    echo [INFO] Engine traces: Alexander only.
)

:PLAYER_PARAMS_EXAMPLES

:: --- MODIFICA FLUSSO C ---
set "MAX_EXAMPLES=5"
if not "!ANALYSIS_MODE!"=="3" (
    set /p "MAX_EX_IN=Enter Max Examples per category (default 5): "
    if not "!MAX_EX_IN!"=="" set "MAX_EXAMPLES=!MAX_EX_IN!"
)

if "!ANALYSIS_MODE!"=="3" (
    set "PLAYER_NAME=Narrative"
    set "CLEAN_NAME=Narrative"
) else (
    set /p "PLAYER_NAME=Enter TARGET PLAYER Name: "
    set "CLEAN_NAME=!PLAYER_NAME: =_!"
    set "CLEAN_NAME=!CLEAN_NAME:.=_!"
    set "CLEAN_NAME=!CLEAN_NAME:,=_!"
)

echo.
echo STARTING ANALYSIS...
echo Input: "!PGN_FILE!"
echo.

set "CMD_BASE=!EXE_PATH! "!PGN_FILE!" --traits-ptr "!TRAITS_PTR!" --player-elo !PLAYER_ELO!"

:: Esecuzione A
if "!ANALYSIS_MODE!"=="1" (
    !CMD_BASE! --mode analyze --player-name "!PLAYER_NAME!" --output-avatar "!OUTPUT_DIR!\avatar_!CLEAN_NAME!.avt" --output-report "!OUTPUT_DIR!\report_!CLEAN_NAME!.html" --engine-path "!ENGINE_PATH!" --concurrency !CONCURRENCY! --time-per-move !TIME_PER_MOVE! --threads !THREADS! --hash !HASH! --variety !VARIETY! !SYZYGY_ARG! !SHASH_ARG! --max-examples !MAX_EXAMPLES! --log-file "output\debug_flow_a.txt" --verbose
    goto :FINISH
)

:: Esecuzione B
if "!ANALYSIS_MODE!"=="2" (
    !CMD_BASE! --mode generate --player-name "!PLAYER_NAME!" --output-avatar "!OUTPUT_DIR!\avatar_!CLEAN_NAME!.avt" --output-report "!OUTPUT_DIR!\report_!CLEAN_NAME!.html" --engine-path "!ENGINE_PATH!" !SNAPSHOT_ARG! !CLOCKS_ARG! !SHASH_ARG! !ENGINE_ARG! --no-cache --max-examples !MAX_EXAMPLES! --log-file "output\debug_flow_b.txt" --verbose
    goto :FINISH
)

:: Esecuzione C
if "!ANALYSIS_MODE!"=="3" (
    !CMD_BASE! --only_detailed_human_analysis --output-detailed-pgn "!OUTPUT_DIR!\story.pgn" --engine-path "!ENGINE_PATH!" --concurrency !CONCURRENCY! --time-per-move !TIME_PER_MOVE! --threads !THREADS! --hash !HASH! --variety !VARIETY! !SYZYGY_ARG! !LICHESS_ARG! !TIME_AN_ARG! --log-file "output\debug_flow_c.txt" --verbose
    goto :FINISH
)

:FINISH
if %errorlevel% equ 0 (
    echo.
    echo [OK] OPERATION COMPLETED SUCCESSFULLY.
) else (
    echo.
    echo [ERROR] Something went wrong. Exit Code: %errorlevel%
)
pause
goto :eof

:: =========================================================
:: CHOOSE_DATABASE: elenco numerato dei database tra cui scegliere.
:: Entrata: DB_TITLE, DB_COUNT, DB_1..DB_n, DB_DEFAULT. Uscita: PGN_FILE.
:: Si risponde con un numero oppure con il percorso di un altro PGN.
:: =========================================================
:CHOOSE_DATABASE
echo.
echo --- !DB_TITLE! ---
if "!DB_COUNT!"=="0" goto :CHOOSE_DATABASE_NONE
set "DB_DEFAULT_INDEX=1"
for /l %%I in (1,1,!DB_COUNT!) do (
    echo   [%%I] !DB_%%I!
    if /i "!DB_%%I!"=="!DB_DEFAULT!" set "DB_DEFAULT_INDEX=%%I"
)
set "DB_IN="
set /p "DB_IN=Select the database: number, or path of another PGN [Default: !DB_DEFAULT_INDEX!]: "
if not defined DB_IN set "DB_IN=!DB_DEFAULT_INDEX!"
set "DB_IN=!DB_IN:"=!"
set "DB_IS_NUM=1"
for /f "delims=0123456789" %%A in ("!DB_IN!") do set "DB_IS_NUM="
if not defined DB_IS_NUM goto :CHOOSE_DATABASE_PATH
if not defined DB_!DB_IN! set "DB_IN=!DB_DEFAULT_INDEX!"
for %%N in (!DB_IN!) do set "PGN_FILE=!DB_%%N!"
goto :CHOOSE_DATABASE_DONE
:CHOOSE_DATABASE_PATH
set "PGN_FILE=!DB_IN!"
goto :CHOOSE_DATABASE_DONE
:CHOOSE_DATABASE_NONE
echo [WARN] No PGN database found.
set /p "PGN_FILE=Enter the PGN path: "
set "PGN_FILE=!PGN_FILE:"=!"
:CHOOSE_DATABASE_DONE
echo Database: "!PGN_FILE!"
goto :eof
