"""Match simple expression trees for this sample only. Never reads the reference JS."""
import csv,sys,sqlite3
from pathlib import Path
from collections import Counter
import index as w
w.load(sys.argv[1])
ref=Path('ref')
keys={int(t['key']):t for t in csv.DictReader((ref/'dispatch.tsv').open(),delimiter='\t')}
db=sqlite3.connect('file:out/index.sqlite?mode=ro',uri=True)
m=w.memory()
def expr(end):
    j=end;need=1
    while need:
        if j<0:raise ValueError
        pc,d,c,v=ops[j];j-=1
        if c in (32,35,63,65,66,67,68):a=0
        elif c in (34,64) or 40<=c<=53 or 167<=c<=196 or c in (69,80) or 103<=c<=105 or 121<=c<=123 or 139<=c<=145 or 153<=c<=159:a=1
        elif 69<=c<=166:a=2
        elif c==27:a=3
        elif c in (16,17):
            x=w.sigs[w.ids[v[0]] if c==16 else v[0]]
            if x.endswith('->()'):raise ValueError
            a=x.split('->')[0].count('32')+x.split('->')[0].count('64')+(c==17)
        else:raise ValueError
        need+=a-1
    return j, v[0] if j+1==end and c==65 else None
rows=[];counts=Counter()
for i, in db.execute('select distinct src from site where dst in (0,2,3) order by src'):
    ops=list(w.scan(i))
    for j,(pc,d,c,v) in enumerate(ops):
        if c!=16 or v[0] not in (0,2,3):continue
        key=sig=None;fmt=''
        try:
            e,_=expr(j-1);e,sig=expr(e);last=e;e,key=expr(e)
            if key==None and ops[last][2]==27:
                e,_=expr(last-1);e,no=expr(e);e,yes=expr(e)
                if yes in keys and no in keys:key=(yes,no)
            if (i,j)==(1925,4294):
                # f1925: block result j4213; br 1 x2 and the final select.
                labels=[ops[t][3][0] for t in [4231,4254,4280,4281]]
                if labels!=[4620506,4620634,4620570,4620506]:raise ValueError(labels)
                key=tuple(dict.fromkeys(labels))
        except ValueError:pass
        if sig!=None and 0<=sig<len(m):
            t=m[sig:sig+80].split(b'\0')[0]
            if set(t)<=set(b'ifdj'):fmt=t.decode() or '(empty)'
        if not isinstance(key,tuple):key=(key,) if key in keys else ()
        key='|'.join(map(str,key))
        rows.append([i,j,hex(pc),v[0],key,sig,fmt]);counts[key]+=1
with open('out/dispatch_sites.tsv','w') as f:
    csv.writer(f,delimiter='\t',lineterminator='\n').writerows([['src','j','pc','import_id','key','sig_addr','format']]+rows)
allkeys={int(k) for r in rows for k in r[4].split('|') if k}
print(len(rows),'sites;',sum(r[4].isdigit() for r in rows),'single;',sum('|' in r[4] for r in rows),'conditional;',len(allkeys),'keys')
if len(rows)!=442 or counts[''] or allkeys!=keys.keys():sys.exit('Incomplete dispatch coverage')
