import sys
import os
import logging
import multiprocessing
import traceback

# Configurazione base del logging
logging.basicConfig(
    level=logging.INFO,
    format='%(asctime)s - %(name)s - %(levelname)s - %(message)s'
)

# Aggiunge la directory src al path per gli import
sys.path.insert(0, os.path.join(os.path.dirname(__file__), 'src'))

def exception_handler(type, value, tb):
    """
    Gestore globale delle eccezioni per catturare crash non gestiti nel log.
    """
    logger = logging.getLogger("root")
    # Se il logger è configurato, usa quello, altrimenti stampa su stderr
    if logger.handlers:
        logger.critical("Uncaught exception:", exc_info=(type, value, tb))
    else:
        traceback.print_exception(type, value, tb)

# Installa il gestore delle eccezioni
sys.excepthook = exception_handler

def main():
    """Punto di ingresso principale dell'applicazione."""
    try:
        # Parsing degli argomenti
        from main_human_analyzer.cli_parser import create_arg_parser
        parser = create_arg_parser()
        
        # Aggiungo gli argomenti per il Flusso E (USANDO UN FLAG DEDICATO)
        parser.add_argument("--flusso-e-batch", action="store_true", help="Avvia il Flusso E (DB Improver)")
        parser.add_argument("--output-pgn", type=str, default="output/improved_database.pgn", help="Percorso del file PGN in output per il Flusso E")
        parser.add_argument("--max-ply", type=int, default=60, help="Taglio a quale semimossa (default: 60)")
        parser.add_argument("--wp-threshold", type=float, default=0.51,
                            help="Flusso E: Win Probability minima per assegnare la vittoria, fra 0.51 e 1.0. Default 0.51 = "
                                 "la regola: Win Probability del Bianco al taglio 50%% = patta, sopra vince il Bianco, "
                                 "sotto il Nero; con T piu' alta vince il Bianco da T, il Nero fino a 1 - T, in mezzo patta")
        parser.add_argument("--level-elo", type=int, default=0, help="Livellamento ELO da applicare (0 per disabilitare)")
        parser.add_argument("--no-elo-update", action="store_true",
                            help="Flusso E: lascia WhiteElo/BlackElo come nel PGN di partenza. Di default, dopo "
                                 "l'aggiudicazione, l'Elo dei giocatori viene aggiornato ai nuovi risultati, in ordine "
                                 "di data (rapporto: <output>_elo.txt); con --level-elo l'aggiornamento non si applica")
        
        args = parser.parse_args()
        
        if getattr(args, 'flusso_l_card', False):
            from main_human_analyzer.flusso_l import run_flusso_l
            return run_flusso_l(args)

        # --- CONFIGURAZIONE LOGGING ROBUSTA (UTF-8) ---
        if args.log_file:
            try:
                file_handler = logging.FileHandler(args.log_file, mode='w', encoding='utf-8')
                file_handler.setFormatter(logging.Formatter('%(asctime)s - %(name)s - %(levelname)s - %(message)s'))
                logging.getLogger().addHandler(file_handler)
            except Exception as e:
                print(f"Failed to setup log file: {e}")

        # Imposta verbosità se richiesto
        if args.verbose:
            logging.getLogger().setLevel(logging.DEBUG)

        # ==============================================================================
        # FLOW M / 13: PLAYER DATABASE (partite annotate cumulative, scheda e avatar per versioni)
        # ==============================================================================
        if getattr(args, 'flusso_m_update', False) or getattr(args, 'db_status', False) or \
                getattr(args, 'rollback_avatar', False) or getattr(args, 'promote_avatar', None):
            from main_human_analyzer.parallel_executor import setup_multiprocessing
            setup_multiprocessing()
            from main_human_analyzer.flusso_m import run_flusso_m
            return run_flusso_m(args)

        # ==============================================================================
        # FLOW N / 14: CHESS SCHOOL ANNOTATOR (la vista della scuola prima di ogni mossa del giocatore)
        # ==============================================================================
        if getattr(args, 'flusso_n_school', False):
            from main_human_analyzer.flusso_n import run_flusso_n
            return run_flusso_n(args)

        # ==============================================================================
        # FLOW J: REPERTOIRE BUILDER (il repertorio Polyglot .bin del giocatore, dalle sue partite)
        # ==============================================================================
        if getattr(args, 'flusso_j_builder', False):
            from main_human_analyzer.flusso_j import run_flusso_j
            return run_flusso_j(args)

        # ==============================================================================
        # FLOW K: QUALITY GAMES DOWNLOADER (le partite di qualita' piu' recenti di una fascia Elo, dalla rete)
        # ==============================================================================
        if getattr(args, 'flusso_k_downloader', False):
            from main_human_analyzer.flusso_k import run_flusso_k
            return run_flusso_k(args)

        # ==============================================================================
        # FLOW I: GOOD GAMES COLLECTOR (le partite buone del giocatore, pronte per il Flusso A)
        # ==============================================================================
        if getattr(args, 'flusso_i_collector', False):
            from main_human_analyzer.flusso_i import run_flusso_i
            return run_flusso_i(args)

        # ==============================================================================
        # FLOW H: REPERTOIRE ADVISOR (differenze fra due libri Polyglot come consigli)
        # ==============================================================================
        if getattr(args, 'flusso_h_advisor', False):
            from main_human_analyzer.flusso_h import run_flusso_h
            return run_flusso_h(args)

        # ==============================================================================
        # [NUOVO] FLOW F: EXPERIENCE IMPROVER (PGN, ZOBRIST ESTERNO & TRATTI)
        # ==============================================================================
        if getattr(args, 'flusso_f_batch', False):
            from main_human_analyzer.config import load_config_from_args_safe
            config = load_config_from_args_safe(args)
            
            from main_human_analyzer.flusso_f import run_flusso_f
            return run_flusso_f(config) or 0

        # ==============================================================================
        # FLOW G: AVATAR ENGINE GENERATOR
        # ==============================================================================
        if getattr(args, 'flusso_g_generator', False):
            from main_human_analyzer.flusso_g import run_flusso_g
            return run_flusso_g(args) or 0
                        
        # ==============================================================================
        # 0. FLOW E: DB IMPROVER BATCH
        # ==============================================================================
        if getattr(args, 'flusso_e_batch', False):
            from main_human_analyzer.config import load_config_from_args_safe
            config = load_config_from_args_safe(args)
            
            from main_human_analyzer.flusso_e import run_flusso_e
            return run_flusso_e(config) or 0
        
        # ==============================================================================
        # 1. FLOW D: CORRECTIVE STRATEGIC COACH (Shashin + Makogonov + Traits .ptr)
        # ==============================================================================
        if hasattr(args, 'only_flow_d_strategy') and args.only_flow_d_strategy:
            logging.info("=" * 60)
            logging.info("CORRECTIVE STRATEGIC COACH ACTIVATED (FLOW D)")
            logging.info("=" * 60)

            if not os.path.exists(args.pgn_file):
                logging.error(f"Input PGN file not found: {args.pgn_file}")
                return 1

            args.output_avatar = None
            args.output_html = None

            final_traits_path = getattr(args, 'traits_ptr', 'analysis_data/traits.ptr')

            try:
                from human_analytics.flow_d_coordinator import FlowDCoordinator

                flow_d_config = {
                    'pgn_file': args.pgn_file,
                    'engine_path': getattr(args, 'engine_path', 'shashchess'),
                    'concurrency': getattr(args, 'concurrency', 1),
                    'output_detailed_pgn': getattr(args, 'output_detailed_pgn', None),
                    'time_per_move': getattr(args, 'time_per_move', 1000),
                    'traits_ptr': final_traits_path,
                    'threads': getattr(args, 'threads', 1),
                    'hash': getattr(args, 'hash', 128),
                    'syzygy_path': getattr(args, 'syzygy_path', None)
                }

                coordinator = FlowDCoordinator(flow_d_config)
                result = coordinator.execute()

                if result == 0:
                    logging.info("=" * 60)
                    logging.info("FLOW D COMPLETED SUCCESSFULLY")
                    logging.info("=" * 60)
                else:
                    logging.error("FLOW D FAILED")
                
                return result

            except ImportError as e:
                logging.error(f"Flow D Import Error: {e}")
                return 1
            except Exception as e:
                logging.error(f"Flow D Execution Error: {e}", exc_info=True)
                return 1

        # ==============================================================================
        # 2. FLOW C: DETAILED HUMAN ANALYSIS
        # ==============================================================================
        elif args.only_detailed_human_analysis:
            logging.info("=" * 60)
            logging.info("DETAILED HUMAN ANALYSIS MODE ACTIVATED (FLOW C)")
            logging.info("=" * 60)
            
            if not os.path.exists(args.pgn_file):
                logging.error(f"Input PGN file not found: {args.pgn_file}")
                return 1
            
            args.output_avatar = None
            args.output_html = None
            
            if hasattr(args, 'output_avatar') and args.output_avatar:
                logging.warning("Avatar generation disabled in Detailed Analysis mode")
                args.output_avatar = None
            
            if hasattr(args, 'output_html') and args.output_html:
                logging.warning("HTML report generation disabled in Detailed Analysis mode")
                args.output_html = None
            
            if not hasattr(args, 'player_elo') or args.player_elo is None:
                args.player_elo = 1600
                logging.info(f"Using default ELO for analysis: {args.player_elo}")
            
            if not hasattr(args, 'player_name') or args.player_name is None:
                args.player_name = "Both Players (Detailed Analysis)"
            
            try:
                from human_analytics.coordinator import DetailedHumanAnalysisCoordinator
                
                flow_c_config = {
                    'pgn_file': args.pgn_file,
                    'engine_path': getattr(args, 'engine_path', 'alexander'),
                    'traits_ptr': getattr(args, 'traits_ptr', 'analysis_data/traits.ptr'),
                    'time_per_move': getattr(args, 'time_per_move', 2000),
                    'redundancy_threshold': getattr(args, 'redundancy_threshold', 15),
                    'include_lichess': getattr(args, 'include_lichess', True),
                    'enable_time_analysis': getattr(args, 'enable_time_analysis', True),
                    'output_detailed_pgn': getattr(args, 'output_detailed_pgn', None),
                    'player_elo': args.player_elo,
                    'concurrency': getattr(args, 'concurrency', 1),
                    'variety': getattr(args, 'variety', 'Off')
                }
                
                coordinator = DetailedHumanAnalysisCoordinator(flow_c_config)
                return coordinator.execute()
                
            except Exception as e:
                logging.error(f"FLOW C FAILED: {e}", exc_info=True)
                return 1
        
        # ==============================================================================
        # 3. LEGACY FLOWS (A/B)
        # ==============================================================================
        else:
            if not getattr(args, 'player_elo', None) or not getattr(args, 'player_name', None):
                parser.error("Flows A/B require --player-elo and --player-name")
            
            if not os.path.exists(args.pgn_file):
                logging.error(f"Input file not found: {args.pgn_file}")
                return 1
            
            if args.engine_path and not os.path.exists(args.engine_path):
                logging.warning(f"Engine path not found: {args.engine_path}")
                logging.warning("Will try to use 'alexander' from system PATH")
            
            from main_human_analyzer.parallel_executor import setup_multiprocessing
            setup_multiprocessing()
            
            from main_human_analyzer.workflow_orchestrator import WorkflowOrchestrator
            orchestrator = WorkflowOrchestrator(args)
            return orchestrator.run()
            
    except KeyboardInterrupt:
        logging.info("\nOperation cancelled by user")
        return 130
    except SystemExit as e:
        return e.code
    except Exception as e:
        logging.critical(f"Unexpected error in main: {e}", exc_info=True)
        return 1

if __name__ == "__main__":
    multiprocessing.freeze_support()
    sys.exit(main())
