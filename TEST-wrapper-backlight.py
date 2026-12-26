"""Private simulated backlight restore failure; no hardware."""
from pathlib import Path
import tempfile,subprocess,os
source=Path(__file__).with_name('autorun.sh').read_text()
with tempfile.TemporaryDirectory() as td:
 b=Path(td);(b/'sampleboot').mkdir();(b/'bin').mkdir();trace=b/'trace'
 for k,cmd in {'id':'echo 0','stat':'echo tmpfs','dd':':','sha256sum':'echo 2b1ce171e951c90bf08cf375d7db9065f1782745b07a436bb2d22fdaabba0af0','systemctl':'echo "$1" >> "$TEST_TRACE"'}.items():
  p=b/'bin'/k;p.write_text('#!/bin/sh\n'+cmd+'\n');p.chmod(0o755)
 script=b/'autorun.sh';script.write_text(source.replace('/run/sampleboot.',str(b)+'/run-sampleboot.').replace('/run/atb-selector.lock',str(b)+'/selector.lock').replace('/run/atb-diagnostic.',str(b)+'/atb-diagnostic.').replace('/run/atb-last.log',str(b)+'/atb-last.log'))
 p=b/'sampleboot/atb';p.write_text('''#!/bin/sh
case "$1" in
--validate) exit 0;;
--restore-audio) exit 0;;
--resolve) echo 'stock|'; exit 0;;
esac
if [ -f "$ATB_RESUME_PATH" ]; then echo selector-resumed >> "$TEST_TRACE"; exit 14;fi
printf '4 0 0\\n' > "$ATB_RESUME_PATH"
exit 66
''');p.chmod(0o755)
 p=b/'sampleboot/atb-player';p.write_text('''#!/bin/sh
if [ "$1" = --restore-backlight ]; then echo restore-failed >> "$TEST_TRACE"; exit 1;fi
echo player-start >> "$TEST_TRACE"
printf '3\\n' > "$EMUPLER_STATE_DIR/backlight-snapshot"
exit 0
''');p.chmod(0o755)
 (b/'sampleboot/selector.cfg').write_text('fixture\n')
 e=dict(os.environ,PATH=str(b/'bin')+':'+os.environ['PATH'],TEST_TRACE=str(trace))
 subprocess.run(['sh',str(script)],env=e,check=True)
 observed=trace.read_text().splitlines();print('Mock sequence:',observed)
 assert observed==['stop','player-start','restore-failed','restore-failed','start'],observed
 dirs=list(b.glob('run-sampleboot.*'));assert(len(dirs)==1 and (dirs[0]/'backlight-snapshot').read_text()=='3\n' and (dirs[0]/'player').is_file())
 assert('backlight restore failed after Player' in (b/'atb-last.log').read_text())
 print('Fail-closed backlight cleanup, no selector re-entry, original snapshot/player retained, stock fallback PASS')
