"""Private offline dispatcher test with isolated mock services and no hardware."""
import tempfile,subprocess,os
from pathlib import Path
src=Path(__file__).with_name('autorun.sh').read_text()
cases={
  'sampqol':['stop','start','sampqol'],
  'arpeggigator':['stop','arpeggigator','start'],
  'arp_early_zero':['stop','start'],
  'disallowed_firmware':[],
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
 for k,cmd in {'id':'echo 0','stat':'echo tmpfs', 'dd':':', 'sha256sum':'if [ "$TEST_CASE" = disallowed_firmware ]; then echo INVALID; else echo 2b1ce171e951c90bf08cf375d7db9065f1782745b07a436bb2d22fdaabba0af0; fi',
  'systemctl':'echo "$1" >> "$TEST_TRACE"; if [ "$TEST_CASE:$1" = startfail:start ]; then exit 1; fi'}.items():
  p=mocks/k;p.write_text('#!/bin/sh\n'+cmd+'\n');p.chmod(0o755)
 for name,expected in cases.items():
  b=base/name;b.mkdir();(b/'sampleboot').mkdir()
  (b/'autorun.sh').write_text(src.replace('/run/sampleboot.', str(b)+'/run-sampleboot.'))
  trace=b/'trace'
  p=b/'sampleboot/sampleselect'
  p.write_text("""#!/bin/sh
case "$1" in
--validate) [ "$TEST_CASE" != invalid ]; exit $? ;;
--resolve)
 case "$TEST_CASE" in
 stock) echo 'stock|'; exit 0 ;;
 bad) exit 64 ;;
 arpeggigator|arp_early_zero) mode=stop-stock; item=arpeggigator ;;
 fail|startfail) mode=start-stock; item=emupler ;;
 *) mode=start-stock; item=$TEST_CASE ;;
 esac
 printf '%s|%s/sampleboot/%s/autorun.sh\n' "$mode" "$4" "$item"; exit 0 ;;
*) [ "$TEST_CASE" = selectorfail ] && exit 64; exit 4 ;;
esac
""")
  p.chmod(0o755)
  (b/'sampleboot/selector.cfg').write_text('mock\n')
  for app in ('emupler','arpeggigator','sampleterm','sampqol'):
   d=b/'sampleboot'/app;d.mkdir()
   (d/'autorun.sh').write_text('[ "$TEST_CASE" = arp_early_zero ] && exit 0\necho '+app+' >> "$TEST_TRACE"\n[ "$TEST_CASE" != fail ]\n')
  e=dict(os.environ,PATH=str(mocks)+':'+os.environ['PATH'],TEST_CASE=name,TEST_TRACE=str(trace))
  subprocess.run(['sh',str(b/'autorun.sh')],env=e,check=True)
  observed=trace.read_text().splitlines() if trace.exists() else []
  assert observed==expected,(name,expected,observed)
  assert not list(b.glob('run-sampleboot.*'))
  print(name,'PASS')
