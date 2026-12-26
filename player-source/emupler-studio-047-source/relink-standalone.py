#!/usr/bin/env python3
"""Replay Studio linker arguments using user-provided exact/rebuilt ordinary objects and libraries."""
from pathlib import Path
import hashlib,json,os,subprocess,sys
if not 3<=len(sys.argv)<=4:
 sys.exit('Usage: relink-standalone.py PREPARED-INPUT-DIR OUTPUT [ALTERNATE-FFMPEG-LIBRARY-DIR]')
d=Path(sys.argv[1]).resolve();out=Path(sys.argv[2]).absolute()
override=Path(sys.argv[3]).resolve() if len(sys.argv)==4 else None
valid={'libavformat.a','libavcodec.a','libswscale.a','libswresample.a','libavutil.a'}
manifest={}
for row in (d/'INPUT-SHA256SUMS').read_text().splitlines():
 expected,name=row.split()
 if not name or Path(name).name != name or name in ('.','..') or name in manifest:
  sys.exit('Invalid or duplicate manifest filename')
 orig=d/name
 if not orig.is_file() or orig.is_symlink() or hashlib.sha256(orig.read_bytes()).hexdigest()!=expected:
  sys.exit('Input hash or file check failed: '+name)
 manifest[name]=orig
if out.exists() or out.is_symlink() or not out.parent.is_dir():
 sys.exit('Output must be a new file in an existing directory')
def arg(x):
 if x=='OUTPUT':return str(out)
 if x.startswith('INPUT:'):
  name=x[6:]
  if name not in manifest:
   sys.exit('Unlisted linker input: '+name)
  if override and name in valid and (override/name).is_file():
   return str(override/name)
  return str(manifest[name])
 return x
args=[arg(t) for t in json.loads((d/'link-arguments.json').read_text())]
subprocess.run([os.environ.get('ZIG','zig'),*args],check=True)
subprocess.run([os.environ.get('LLVM_STRIP','llvm-strip'),'--strip-unneeded',str(out)],check=True)
print(hashlib.sha256(out.read_bytes()).hexdigest(),out)
