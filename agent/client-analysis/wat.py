"""Select numeric function headers in ordinary, non-minified WABT wasm2wat output."""
import sys,re
wanted=set(map(int,sys.argv[2:]));seen=set();active=False
with open(sys.argv[1],encoding='utf-8') as f:
    for line in f:
        if line.startswith('  (') or line.startswith(')'):
            m=re.match(r'^  \(func \(;(\d+);\)',line)
            active=bool(m) and int(m[1]) in wanted
            if active:seen.add(int(m[1]))
        if active:sys.stdout.write(line)
if wanted-seen:sys.exit(f'No numeric header for {wanted-seen}. Use wasm2wat without --generate-names or use index.py fn.')
