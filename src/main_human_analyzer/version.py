# src/main_human_analyzer/version.py
"""
Versions written into the outputs, so that every number can be traced back to the code that made it.

- ANALYZER_VERSION      the analyzer itself (annotated PGN headers, card, manifest of the player database).
- CARD_SCHEMA_VERSION   the data embedded in the technical card (blocks fr-data, card-meta, card-games).
                        Contract (paragraph 3.2 of the feasibility study): within the same major version
                        fields are only added, never renamed or removed, and an existing metric keeps its
                        definition; a new definition is a new metric with a new identifier.
                        1.0: cards made before this version (no card-meta block).
                        1.1: card-meta, card-games, game references and occurrences of the positions.
                        2.0: card-meta without avatar_tune_depth (1.1): the weights of the avatar come from the
                             annotations, not from a tuning with the engine; with analysis_movetime_ms, the time
                             per move of the analysis, at which the avatar file is used. Flow 12 / L reads from it
                             (or from the provenance of the annotations) the time per move of the avatar.
                        2.1: card-meta chess_school (the chess school of the player, a .ont file of Alexander 10:
                             its file, principles and the check on the games kept apart, or why it was not
                             generated); the trace of a position that is not quiescent (kind 'q': what is pending).
                             With Alexander 10 the static analysis, and what the card draws from it, covers the
                             quiescent positions only: the engine of the annotations says which (the player
                             database never mixes annotations of different engines).
                        2.2: the statistics have the category position_kind (tactical moments: a check, a tactic
                             or a threat pending; quiet positions: positional decisions), filled only by annotations
                             of Alexander 10, which say whether a position is quiescent; the pending moves of the
                             traces of kind 'q' are in SAN. The evidence package of the competitive profile adds
                             (fields only added) the definitions D.., the errors of every row, the ranges of five
                             moves, the peak of the serious errors crossed with phase, kind and Shashin macro-area,
                             the rounds of the tournaments, the colour and the reaction to an error.
- GAMES_SCHEMA_VERSION  the games embedded in the card (block card-games), read by the offline card.
- PLAYER_DB_SCHEMA      the manifest of the cumulative annotated database of a player (Flow 13 / M).
"""

ANALYZER_VERSION = "2.6.7"
CARD_SCHEMA_VERSION = "2.2.0"
GAMES_SCHEMA_VERSION = 1
PLAYER_DB_SCHEMA = 1
