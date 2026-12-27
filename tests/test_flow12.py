import base64,json,subprocess,sys,tempfile,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];sys.path.insert(0,str(ROOT/'src'))
from main_human_analyzer.flusso_l import *
from main_human_analyzer.cli_parser import create_arg_parser
FEN='rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1'
class Tests(unittest.TestCase):
 def setUp(self):
  self.temp=tempfile.TemporaryDirectory();self.addCleanup(self.temp.cleanup);self.d=Path(self.temp.name);self.r=self.d/'Report ! &.html';self.a=self.d/'Avatar ! &.avt';self.o=self.d/'out.html'
  self.raw=('\ufeff<html><head></head><body>\r\n<p><strong>Player:</strong> Test &amp; Fixture</p><p><strong>Elo:</strong> 2150</p><script id="fr-data">'+json.dumps({'positions':[{'f':FEN}]})+'</script><script id="trace-data">UNCHANGED</script></body></html>').encode();self.r.write_bytes(self.raw);self.avt=('\r\n'.join(k+'=97' for k in sorted(KEYS))+'\r\n').encode();self.a.write_bytes(self.avt)
 def make(self,**k):return package_card(self.r,self.a,self.o,**k)
 def test_01_preservation(self):
  self.make();self.assertEqual(strip_integration(self.o.read_bytes().decode()).encode(),self.raw)
 def test_02_avatar_bytes(self):
  self.make();p=CardParser();p.feed(self.o.read_text());self.assertEqual(base64.b64decode(p.scripts['embedded-profile']),self.avt)
 def test_03_deterministic(self):
  self.make();a=self.o.read_bytes();self.make(overwrite=True);self.assertEqual(a,self.o.read_bytes())
 def test_04_repackage(self):
  self.make();o=self.d/'second.html';package_card(self.o,self.a,o);self.assertEqual(self.o.read_bytes(),o.read_bytes())
 def test_05_output_exists(self):
  self.make()
  with self.assertRaises(CardError):self.make()
 def test_06_input_protected(self):
  with self.assertRaises(CardError):package_card(self.r,self.a,self.r,overwrite=True)
 def test_07_bad_weight(self):
  self.a.write_bytes(self.avt.replace(b'=97',b'=101',1))
  with self.assertRaises(CardError):self.make()
 def test_08_missing_weight(self):
  self.a.write_bytes(b'\n'.join(self.avt.splitlines()[1:]))
  with self.assertRaises(CardError):self.make()
 def test_09_duplicate_weight(self):
  self.a.write_bytes(self.avt+self.avt.splitlines()[0])
  with self.assertRaises(CardError):self.make()
 def test_10_bad_fen(self):
  self.r.write_bytes(self.raw.replace(FEN.encode(),b'bad fen'))
  with self.assertRaises(CardError):self.make()
 def test_11_illegal_fen(self):
  self.r.write_bytes(self.raw.replace(FEN.encode(),b'8/8/8/8/8/8/8/8 w - - 0 1'))
  with self.assertRaises(CardError):self.make()
 def test_12_legacy(self):
  self.r.write_bytes(self.raw.replace(b'</body>',b'<dialog id="avatar-play"></dialog></body>'))
  with self.assertRaises(CardError):self.make()
 def test_13_injection(self):
  name='A </script><script>alert(1)</script>';self.make(player_name=name);p=CardParser();p.feed(self.o.read_text());self.assertEqual(json.loads(p.scripts['flow12-config'])['player'],name)
 def test_14_bad_markers(self):
  self.r.write_bytes(self.raw+b'<!-- FLOW12_BODY_BEGIN -->')
  with self.assertRaises(CardError):self.make()
 def test_15_bad_json(self):
  self.r.write_bytes(self.raw.replace(b'"positions":',b'"positions"'))
  with self.assertRaises(CardError):self.make()
 def test_16_bom_avatar(self):
  self.a.write_bytes(b'\xef\xbb\xbf'+self.avt)
  with self.assertRaises(CardError):self.make()
 def test_17_custom_elo(self):
  _,i=self.make(engine_elo=1600);self.assertEqual(i['engine_elo_configuration'],1600)
 def test_18_bad_elo(self):
  with self.assertRaises(CardError):self.make(engine_elo=9999)
 def test_19_cli(self):
  c=[sys.executable,str(ROOT/'main.py'),'--flusso-l-card','--input-card',str(self.r),'--input-avt',str(self.a),'--output-card',str(self.o)];self.assertEqual(subprocess.run(c,capture_output=True).returncode,0);self.assertNotEqual(subprocess.run(c,capture_output=True).returncode,0)
 def test_20_old_flags_bundle(self):
  self.assertTrue(load_bundle()[1]['sha256'])
  for flag in ['--flusso-f-batch','--flusso-g-generator','--flusso-h-advisor','--flusso-i-collector','--flusso-j-builder','--flusso-k-downloader']:self.assertTrue(vars(create_arg_parser().parse_args([flag]))[flag[2:].replace('-','_')])
 def test_21_legacy_examples_have_static_links(self):
  extra='<div class="example"><strong>Move played:</strong> e4 <a href="https://lichess.org/analysis/'+FEN.replace(' ','_')+'">View diagram</a></div>'
  self.r.write_bytes(self.raw.replace(b'</body>',extra.encode()+b'</body>'))
  _,info=self.make();output=self.o.read_text()
  self.assertEqual(output.count('class="avatar-open"'),1)
  self.assertIn('href="#avatar='+quote(FEN,safe='')+'"',output)
  self.assertEqual(info['examples_checked'],1)
  self.assertEqual(strip_integration(output),self.r.read_text())
  second=self.d/'second.html';package_card(self.o,self.a,second)
  self.assertEqual(second.read_bytes(),self.o.read_bytes())
 def test_22_reference_markup_uses_existing_fen(self):
  extra='<div class="example" data-fen="'+FEN+'"><div class="pos-fen"><span class="fen">'+FEN+'</span></div><div class="diagram"></div></div>'
  self.r.write_bytes(self.raw.replace(b'</body>',extra.encode()+b'</body>'))
  self.make();output=self.o.read_text()
  self.assertEqual(output.count('class="avatar-open"'),1)
  self.assertNotIn('class="pos-fen flow12-position"',output)
 def test_23_examples_outside_relations(self):
  other=FEN.replace(' w ',' b ')
  extra='<div class="example"><a href="https://lichess.org/analysis/'+other.replace(' ','_')+'">View diagram</a></div>'
  self.r.write_bytes(self.raw.replace(b'</body>',extra.encode()+b'</body>'))
  self.make();p=CardParser();p.feed(self.o.read_text())
  self.assertIn(other,json.loads(p.scripts['flow12-config'])['exampleFens'])
 def test_24_unsupported_example_fails(self):
  self.r.write_bytes(self.raw.replace(b'</body>',b'<div class="example">Missing position</div></body>'))
  with self.assertRaises(CardError):self.make()
 def test_25_no_information_blocks(self):
  self.make();output=self.o.read_text()
  for text in ('Zone di Shashin e crediti fotografici','Posizione e informazioni','Sorgenti di Alexander e licenza','Elo tecnico configurato','avatar-fen','avatar-engine-config','<details'):self.assertNotIn(text,output)
  p=CardParser();p.feed(output)
  for k in ('avatar-licenses','avatar-credits','avatar-source','embedded-source'):self.assertEqual(p.ids.get(k),1,k)
 def test_26_menu_in_flow_order(self):
  for name in ('run.bat','run.sh'):
   numbers=[int(n) for n in re.findall(r'^\s*echo "?\[(\d+)\] FLOW ',(ROOT/name).read_text(encoding='utf-8'),re.M)]
   self.assertEqual(numbers,list(range(1,15)),name)
 def config(self):
  p=CardParser();p.feed(self.o.read_text());return json.loads(p.scripts['flow12-config'])
 def test_27_elo_of_the_card(self):
  _,i=self.make();self.assertEqual((i['engine_elo_configuration'],i['engine_elo_source'],i['card_player_elo']),(2150,'card',2150));self.assertEqual(self.config()['engineElo'],2150)
 def test_28_option_wins_over_card(self):
  _,i=self.make(engine_elo=2500);self.assertEqual((i['engine_elo_configuration'],i['engine_elo_source'],i['card_player_elo']),(2500,'option',2150));self.assertEqual(self.config()['engineElo'],2500)
 def test_29_card_elo_into_engine_range(self):
  for written,used in ((b'900',1320),(b'3300',3190)):
   self.r.write_bytes(self.raw.replace(b'2150',written));_,i=self.make(overwrite=True);self.assertEqual((i['engine_elo_configuration'],i['card_player_elo']),(used,int(written)))
 def test_30_card_without_elo(self):
  self.r.write_bytes(self.raw.replace(b'<p><strong>Elo:</strong> 2150</p>',b''))
  with self.assertRaises(CardError):self.make()
  _,i=self.make(engine_elo=1900);self.assertEqual((i['engine_elo_configuration'],i['engine_elo_source'],i['card_player_elo']),(1900,'option',None))
 def test_31_interactive_asks_only_without_elo(self):
  c=[sys.executable,str(ROOT/'main.py'),'--flusso-l-card','--interactive-card']
  r=subprocess.run(c,input='%s\n%s\n%s\n'%(self.r,self.a,self.o),capture_output=True,text=True);self.assertEqual(r.returncode,0,r.stderr);self.assertEqual(self.config()['engineElo'],2150)
  self.r.write_bytes(self.raw.replace(b'<p><strong>Elo:</strong> 2150</p>',b''));o=self.d/'asked.html'
  r=subprocess.run(c,input='%s\n%s\n%s\n2300\n'%(self.r,self.a,o),capture_output=True,text=True);self.assertEqual(r.returncode,0,r.stderr);self.o=o;self.assertEqual(self.config()['engineElo'],2300)
 def test_32_flows_a_b_write_the_elo(self):
  source=(ROOT/'src'/'main_human_analyzer'/'generators'/'report_generator.py').read_text(encoding='utf-8')
  self.assertIn('<p><strong>Elo:</strong> {int(self.player_elo)}</p>',source);self.assertEqual(card_elo('<p><strong>Elo:</strong> %d</p>'%2412),2412)
 def test_33_limit_strength_in_bundle(self):
  body=(ROOT/'assets'/'flow12'/'body.html').read_text(encoding='utf-8')
  self.assertIn("send('setoption name UCI_LimitStrength value true')",body);self.assertIn("send('setoption name UCI_Elo value ' + config.engineElo)",body)
 def test_34_card_best_move_is_first_candidate(self):
  self.make();output=self.o.read_text();p=CardParser();p.feed(output)
  for k in ('avatar-card-move','avatar-card-best','avatar-card-played','avatar-card-note'):self.assertNotIn(k,p.ids)
  for text in ("phase:'card'","searchMoves:card.uci","' searchmoves ' + data.searchMoves","function searchRest()","lines = new Map([[1, searchContext.forced]])","function searchPlain()","clicked = {fen:"):self.assertIn(text,output)
  for text in ('mossa migliore della scheda','card-best'):self.assertNotIn(text,output)
 def test_35_engine_versions(self):
  engine=json.loads((ROOT/'assets'/'flow12'/'bundle.json').read_text())['engine'];self.assertRegex(engine,r'^Alexander \d')
  _,i=self.make();self.assertEqual((i['embedded_engine'],i['card_analysis_engine'],i['engine_version_mismatch']),(engine,None,False))
  self.r.write_bytes(self.raw.replace(b'"positions"',b'"engines":[{"k":"alexander","n":"Alexander 7.0. Strength limited (UCI_Elo 2399)"}],"positions"',1))
  _,i=self.make(overwrite=True);self.assertEqual((i['card_analysis_engine'],i['engine_version_mismatch']),('Alexander 7.0',True))
  c=self.config();self.assertEqual((c['embeddedEngine'],c['analysisEngine']),(engine,'Alexander 7.0'))
  self.r.write_bytes(self.raw.replace(b'"positions"',('"engines":[{"k":"alexander","n":"%s. Strength limited"}],"positions"'%engine).encode(),1))
  _,i=self.make(overwrite=True);self.assertFalse(i['engine_version_mismatch'])
 def test_42_same_search(self):
  # whatever engine the bundle carries: its own cards, the versions that search as it (same_search_as), any other one
  meta=json.loads((ROOT/'assets'/'flow12'/'bundle.json').read_text());engine,same_as=meta['engine'],meta.get('same_search_as',[])
  self.assertTrue(engine.startswith('Alexander '));self.assertNotIn(engine,same_as)
  for name,mismatch,same in [(engine,False,False),('Alexander 7.0',True,False)]+[(n,False,True) for n in same_as]:
   self.r.write_bytes(self.raw.replace(b'"positions"',('"engines":[{"k":"alexander","n":"%s. Strength limited"}],"positions"'%name).encode(),1))
   _,i=self.make(overwrite=True);self.assertEqual((i['engine_version_mismatch'],i['engine_same_search'],self.config()['sameSearch']),(mismatch,same,same),name)
  self.assertIn("(config.sameSearch ? ', which searches the same way' : '')",self.o.read_text())
 def test_36_progress(self):
  seen=[];package_card(self.r,self.a,self.o,progress=lambda step,steps,text:seen.append((step,steps)))
  self.assertEqual(seen,[(n,6) for n in range(1,7)])
  r=subprocess.run([sys.executable,str(ROOT/'main.py'),'--flusso-l-card','--card-overwrite','--input-card',str(self.r),'--input-avt',str(self.a),'--output-card',str(self.o)],capture_output=True,text=True)
  self.assertEqual(r.returncode,0,r.stderr);lines=r.stdout.splitlines()
  self.assertTrue(lines[0].startswith('Flusso 12 avviato'));self.assertEqual([l[:5] for l in lines[1:7]],['[%d/6]'%n for n in range(1,7)]);self.assertTrue(any(l.startswith('[OK] Flusso 12 completato in') for l in lines))
 def test_37_interactive_wrong_answers_are_asked_again(self):
  credit=self.d/'avatar_logo.txt';credit.write_text('source: FIDE\n');c=[sys.executable,str(ROOT/'main.py'),'--flusso-l-card','--interactive-card']
  answers=[str(self.d/'missing.html'),str(self.r),str(credit),str(self.a),'named']
  r=subprocess.run(c,input='\n'.join(answers)+'\n',capture_output=True,text=True);self.assertEqual(r.returncode,0,r.stdout+r.stderr)
  self.assertIn('non esiste',r.stdout);self.assertIn('"avatar_logo.txt" non e un profilo avatar',r.stdout);self.assertIn(self.a.name,r.stdout)
  self.assertTrue((self.r.parent/'named.html').is_file())
  with self.assertRaises(CardError) as e:package_card(self.r,credit,self.o)
  self.assertIn('avatar_logo.txt',str(e.exception));self.assertIn(self.a.name,str(e.exception))
 def test_38_static_analysis_in_infinite_mode(self):
  self.make();output=self.o.read_text();p=CardParser();p.feed(output)
  for k in ('avatar-trace','avatar-trace-move','avatar-trace-note','avatar-trace-body'):self.assertEqual(p.ids.get(k),1,k)
  for text in ("command('eval');","postMessage({type:'evaldone', requestId:data.requestId});","function verdictText(raw)","'TECHNICAL PARAMETERS AND DETAILS'","requestTrace();","byId('trace').hidden = !infinite;"):self.assertIn(text,output)
 def test_39_board_window_in_english(self):
  self.make();output=self.o.read_text()
  for text in ('Play against the avatar','∞ Infinite analysis','Static analysis · ',json.loads((ROOT/'assets'/'flow12'/'bundle.json').read_text(encoding='utf-8'))['engine']+' engine</span>, GPL v3 licence:',"toLocaleString('en-US'"):self.assertIn(text,output,text)
  for text in ('Gioca contro','Analisi infinita','Analisi statica','al tratto','Tocca a te','Motore Alexander',"'it-IT'"):self.assertNotIn(text,output,text)
 def test_40_win_probability_of_the_side_to_move(self):
  self.make();output=self.o.read_text()
  for text in ("sideName() + ', side to move'","'Win ' + (win/10) + '% · Draw '","function holdFirstLine(lines)","anchor = shown && shown.fen === game.fen() && shown.uci === uci","Win probability of the side to move"):self.assertIn(text,output,text)
  for text in ("zone WP","[win, loss] = [loss, win]","playerProbability","'You, White'"):self.assertNotIn(text,output,text)
 def test_41_search_depth_on_the_speed_of_the_device(self):
  self.make();output=self.o.read_text()
  for text in ("command('go movetime 600');","postMessage({type:'benchdone', requestId:data.requestId});","function depthForSpeed(nps)","(data.depth ? 'go depth ' + data.depth + ' movetime ' : 'go movetime ') + data.moveTime","sessionDepth = depthForSpeed(benchNps);","const wait = MIN_REPLY_MS - (Date.now() - context.started);"):self.assertIn(text,output,text)
  for text in ("moveTime:1500","moveTime:700"):self.assertNotIn(text,output,text)
 def test_43_engine_sources_packed_the_same_way(self):
  import importlib.util,io,tarfile,time
  spec=importlib.util.spec_from_file_location('aggiorna_motore_flow12',ROOT/'aggiorna_motore_flow12.py');tool=importlib.util.module_from_spec(spec);spec.loader.exec_module(tool)
  src=self.d/'Alexander-test';(src/'src').mkdir(parents=True);(src/'Copying.txt').write_text('GPL');(src/'src'/'search.cpp').write_text('int x;');(src/'src'/'search.o').write_bytes(b'obj')
  first=tool.pack_sources(src);time.sleep(1.1);second=tool.pack_sources(src)
  self.assertEqual(first,second);self.assertEqual(first[4:8],b'\0\0\0\0')
  self.assertEqual(sorted(tarfile.open(fileobj=io.BytesIO(first)).getnames()),['Alexander-test/Copying.txt','Alexander-test/src/search.cpp'])
 def test_44_bundle_notes_kept_at_an_update(self):
  import importlib.util
  spec=importlib.util.spec_from_file_location('aggiorna_motore_flow12',ROOT/'aggiorna_motore_flow12.py');tool=importlib.util.module_from_spec(spec);spec.loader.exec_module(tool)
  notes=json.loads((ROOT/'assets'/'flow12'/'bundle.json').read_text())['fixes']
  self.assertEqual(tool.merge_fixes(notes,None),notes);self.assertEqual(tool.merge_fixes(notes,['new',notes[0]]),notes+['new'])
  self.assertEqual(tool.merge_fixes(None,None),[tool.DEFAULT_FIX])
if __name__=='__main__':unittest.main(verbosity=2)
