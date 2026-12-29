"""Write a disassembly-only module. Preserve numeric IDs. No original data or table initializers."""
import index as w
from pathlib import Path
import sys
def enc(x):return bytes([x]) if x<128 else bytes([128|(x&127)])+enc(x>>7)
def blob(x):return enc(len(x))+x
w.load(sys.argv[1])
s=set(map(int,sys.argv[2:]))
if not s or not s.issubset(w.body):sys.exit('choose defined function ids 362..7933')
buf=bytearray(w.b[:8])
for k in [1,2,3,4,5,6]:
    a,n=w.sections[k];buf+=bytes([k])+blob(w.b[a:a+n])
code=bytearray(enc(len(w.body)))
for i,(a,h,z,_) in w.body.items():
    code+=blob(w.b[a:z] if i in s else b'\x00\x00\x0b')
buf+=b'\x0a'+blob(code)
out=Path('out');out.mkdir(exist_ok=True)
(out/'focus.wasm').write_bytes(buf)
print('Disassembly ONLY. True bodies:',sorted(s),'Other bodies are trap stubs. PCs changed.')
