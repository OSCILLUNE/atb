"""Private synthetic log flood; shell mocks only; no real MPC or poweroff."""
from pathlib import Path
import tempfile,subprocess,os
source=Path(__file__).with_name('autorun.sh').read_text()
with tempfile.TemporaryDirectory() as td:
 b=Path(td);(b/'sampleboot').mkdir();(b/'bin').mkdir();trace=b/'trace'
 for k,cmd in {'id':'echo 0','stat':'echo tmpfs','dd':':','sha256sum':'echo 2b1ce171e951c90bf08cf375d7db9065f1782745b07a436bb2d22fdaabba0af0','systemctl':'echo "$1" >> "$TEST_TRACE"'}.items():
  p=b/'bin'/k;p.write_text('#!/bin/sh\n'+cmd+'\n');p.chmod(0o755)
 script=b/'autorun.sh';script.write_text(source.replace('/run/sampleboot.',str(b)+'/run-sampleboot.').replace('/run/atb-selector.lock',str(b)+'/selector.lock').replace('/run/atb-diagnostic.',str(b)+'/atb-diagnostic.').replace('/run/atb-last.log',str(b)+'/atb-last.log'))
 p=b/'sampleboot/atb';p.write_text("""#!/bin/sh
case "$1" in
--validate) exit 0;;
--restore-audio) exit 0;;
--resolve) echo 'stock|'; exit 0;;
esac
/usr/bin/python3 -c 'import sys; sys.stderr.write("X"*262144)'
exit 1
""");p.chmod(0o755)
 (b/'sampleboot/selector.cfg').write_text('fixture\n')
 e=dict(os.environ,PATH=str(b/'bin')+':'+os.environ['PATH'],TEST_TRACE=str(trace))
 result=subprocess.run(['sh',str(script)],env=e,check=True,timeout=10,capture_output=True)
 assert (b/'atb-last.log').stat().st_size==65536
 assert trace.read_text().splitlines()==['stop','start']
 assert len(result.stderr)==65536
 print('Bounded 64KiB log; drained 256KiB without blocking and restored stock PASS')
