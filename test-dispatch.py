"""Private offline dispatcher test with isolated mock services and no hardware."""
import tempfile,subprocess,os
from pathlib import Path
src=Path(__file__).with_name('autorun.sh').read_text()
cases={
  'sampqol':['stop','start','sampqol'],
  'last_slot':['stop','start','last_slot'],
  'max_slot':['stop','start','max_slot'],
  'overflow':['stop','start'],
  'rear_power':['stop','--no-block'],
  'player':['stop','player','selector-resume','start'],
  'player_error':['stop','player','selector-resume','start'],
  'player_power':['stop','player','--no-block'],
  'player_missing':['stop','start'],
  'locked':[],
  'arpeggigator':['stop','arpeggigator','start'],
  'arp_early_zero':['stop','start'],
  'disallowed_firmware':[],
  'unsupported_fw13':[],
  'sampleterm':['stop','start','sampleterm'],
  'emupler':['stop','start','emupler'],
  'stock':['stop','start'],
  'fail':['stop','start','emupler','start'],
  'bad':['stop','start'],
  'invalid':[],
  'selectorfail':['stop','start'],
  'startfail':['stop','start','start'],
}
with tempfile.TemporaryDirectory() as td:
 base=Path(td); mocks=base/'bin';mocks.mkdir()
 for k,cmd in {'id':'echo 0','stat':'echo tmpfs', 'dd':':', 'sha256sum':'if [ "$TEST_CASE" = disallowed_firmware ]; then echo INVALID; elif [ "$TEST_CASE" = unsupported_fw13 ]; then echo 44507c7a7d3029c411b2e3780ea286ca3e08b7e3ffd7b5047d52f73bf5299d1f; else echo 2b1ce171e951c90bf08cf375d7db9065f1782745b07a436bb2d22fdaabba0af0; fi',
  'systemctl':'echo "$1" >> "$TEST_TRACE"; if [ "$TEST_CASE:$1" = startfail:start ]; then exit 1; fi'}.items():
  p=mocks/k;p.write_text('#!/bin/sh\n'+cmd+'\n');p.chmod(0o755)
 for name,expected in cases.items():
  b=base/name;b.mkdir();(b/'sampleboot').mkdir()
  (b/'autorun.sh').write_text(src.replace('/run/sampleboot.', str(b)+'/run-sampleboot.').replace('/run/atb-selector.lock',str(b)+'/selector.lock').replace('/run/atb-diagnostic.',str(b)+'/atb-diagnostic.').replace('/run/atb-last.log',str(b)+'/atb-last.log'))
  trace=b/'trace'
  p=b/'sampleboot/atb'
  p.write_text("""#!/bin/sh
case "$1" in
--validate) [ "$TEST_CASE" != invalid ]; exit $? ;;
--resolve)
 case "$TEST_CASE" in
 stock|player|player_error) echo 'stock|'; exit 0 ;;
 bad) exit 64 ;;
 arpeggigator|arp_early_zero) mode=stop-stock; item=arpeggigator ;;
 fail|startfail) mode=start-stock; item=emupler ;;
 *) mode=start-stock; item=$TEST_CASE ;;
 esac
 printf '%s|%s/sampleboot/%s/autorun.sh\n' "$mode" "$4" "$item"; exit 0 ;;
*) case "$TEST_CASE" in
 player|player_error|player_power)
  if [ -f "$ATB_RESUME_PATH" ]; then
    [ "$TEST_CASE" != player_error ] || [ "$ATB_PLAYER_FAILED" = 1 ] || exit 64
    read -r skin show pos < "$ATB_RESUME_PATH"; if [ "$TEST_CASE" = player ]; then [ "$skin:$show:$pos" = 9:1:7 ] || exit 64; else [ "$skin:$show:$pos" = 4:1:7 ] || exit 64; fi
    rm -f "$ATB_RESUME_PATH"; echo selector-resume >> "$TEST_TRACE"; exit 14
  fi
  [ "$ATB_PLAYER_AVAILABLE" = 1 ] || exit 64
  printf '4 1 7\n' > "$ATB_RESUME_PATH"; exit 66 ;;
 player_missing) exit 66 ;;
 selectorfail) exit 64;; rear_power) exit 65;; last_slot) exit 14;; max_slot) exit 32;; overflow) exit 33;; esac; exit 4 ;;
esac
""")
  p.chmod(0o755)
  if name=='locked':(b/'selector.lock').mkdir()
  if name in ('player','player_error','player_power'):
   player=b/'sampleboot/atb-player'
   player.write_text('''#!/bin/sh
[ "$1" = --player ] && [ "$EMUPLER_THEME" = 4 ] && [ -d "$EMUPLER_STATE_DIR" ] || exit 64
echo player >> "$TEST_TRACE"
case "$TEST_CASE" in player_power) exit 65;; player_error) exit 3;; esac
echo skin=9
exit 0
''')
   player.chmod(0o755)
  (b/'sampleboot/selector.cfg').write_text('mock\n')
  for app in ('emupler','arpeggigator','sampleterm','sampqol','last_slot','max_slot'):
   d=b/'sampleboot'/app;d.mkdir()
   (d/'autorun.sh').write_text('[ "$TEST_CASE" = arp_early_zero ] && exit 0\necho '+app+' >> "$TEST_TRACE"\n[ "$TEST_CASE" != fail ]\n')
  e=dict(os.environ,PATH=str(mocks)+':'+os.environ['PATH'],TEST_CASE=name,TEST_TRACE=str(trace))
  subprocess.run(['sh',str(b/'autorun.sh')],env=e,check=True)
  observed=trace.read_text().splitlines() if trace.exists() else []
  assert observed==expected,(name,expected,observed)
  assert not list(b.glob('run-sampleboot.*'))
  print(name,'PASS')
