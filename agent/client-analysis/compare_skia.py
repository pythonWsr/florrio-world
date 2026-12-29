"""Check local Skia source trees against assertion locations, without fetching code."""
import csv,sys,re
from pathlib import Path
with open('out/skia_lines.tsv') as f:
    refs=sorted(set((r['file'],int(r['line']),r['marker']) for r in csv.DictReader(f,delimiter='\t')))
def hit(text,marker):
    if marker=='ptr':return bool(re.search(r'\bptr\b',text)) and ('ASSERT' in text or 'CHECK' in text)
    return ''.join(marker.split()) in ''.join(text.split())
if not sys.argv[1:]:sys.exit('python3 compare_skia.py ROOT [OTHER_ROOT ...]')
for k,root in enumerate(map(Path,sys.argv[1:]),1):
    files={};rows=[]
    for path,ln,marker in refs:
        if path not in files:
            p=root/path
            files[path]=p.read_text(encoding='utf-8',errors='replace').splitlines() if p.is_file() else []
        lines=files[path]
        hits=[j for j,s in enumerate(lines,1) if hit(s,marker)]
        near=min(hits,key=lambda j:abs(j-ln)) if hits else None
        status='missing_file' if not lines else 'exact' if ln in hits else 'shifted' if hits else 'missing_marker'
        rows.append([path,ln,status,near,near-ln if near else ''])
    dest=Path(f'out/skia_compare_{k}.tsv')
    with dest.open('w',newline='') as f:
        csv.writer(f,delimiter='\t',lineterminator='\n').writerows([['path','target','status','nearest','delta']]+rows)
    print(root,'files',sum(bool(x) for x in files.values()),'/',len(files),'exact',sum(r[2]=='exact' for r in rows),'/',len(refs),dest)
