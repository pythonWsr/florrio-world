"""Read-only analysis of the pinned module. Writes metadata only, never asset contents."""
import base64,csv,json,re,sqlite3,struct,sys,zlib
from collections import Counter
from pathlib import Path
import index as w
w.load(sys.argv[1])
m=bytes(w.memory())+bytes(16)
out=Path('out')
db=sqlite3.connect('file:out/index.sqlite?mode=ro',uri=True)
def require(ok,msg):
    if not ok:raise ValueError(msg)
def u32(p):return struct.unpack_from('<I',m,p)[0]
def cstr(p):return m[p:m.index(0,p)].decode('ascii')
def tsv(file,cols,rows):
    with (out/file).open('w',encoding='utf8',newline='') as f:
        csv.writer(f,delimiter='\t',lineterminator='\n').writerows([cols.split()]+rows)
def xref(p):
    return ','.join(f'f{i}@{a:#x}' for i,a in db.execute('select src,pc from lit where val=? order by pc',(p,)))
evidence=[]
groups={'build':[420988,372030,374899],'sdl':[378655,378683,413906,415082,415574,418136],
'libc++':[4597856,4598196,4608816,4610364,4610412,4610460,4610552,4610644],
'fetch':[426965],'skia':[380693,380732,380774,380817,380863,388791,427914,427972,428047],
'map':[383369,377838,366847],
'inflate':[386535,398780,393373,371080,394754,374955,374573,386581,386558,371055,371998,386261,371027,397808,397780,387064,371105]}
for k,addrs in groups.items():
    for a in addrs:
        seg=next((no for no,start,file,n in w.data if start<=a<start+n),None)
        evidence.append([k,a,seg,cstr(a),xref(a)])
tsv('evidence.tsv','group addr segment marker literal_sites',evidence)
# Manual data-flow anchors, checked against opcodes on each run.
# function, line-number instruction, path instruction, condition instruction or -1
anchors=[(506,180,183,177),(506,194,197,191),(1396,9,12,6),(572,9,12,6),
(593,6,9,-1),(1172,9,12,6),(624,3415,4391,3412),(624,3607,4391,3604),
(1914,347,380,344),(1914,360,380,357),(1914,373,380,370),(1916,1348,1351,1345),
(1916,1370,1373,1367),(1916,1384,1387,1381),(1918,9,12,6),(1405,1715,1718,-1),
(1896,9,12,6),(949,3055,3058,3052),(1902,145,148,142)]
rows=[]
for i,j,h,k in anchors:
    ops=list(w.scan(i))
    def const(t):
        require(ops[t][2]==65 and ops[t+1][2]==54,(i,t))
        return ops[t][3][0]
    path=cstr(const(h)).replace(chr(92),'/').split('/skia/')[1]
    cond=cstr(const(k)) if k>=0 else ('unknown segType' if i==1405 else 'Requested capacity is too large')
    call=next(t for t in range(h,h+10) if ops[t][2:]==(16,(634,)))
    rows.append([path,const(j),cond,i,j,h,call,hex(ops[call][0])])
tsv('skia_lines.tsv','file line marker fn j_line j_path j_call call_pc',sorted(rows))
version=Counter();formats=Counter();sizes=[];uniq=set();maps=0
def layers(ls):
    for l in ls:
        if l.get('type')=='group':layers(l['layers'])
        if l.get('type')!='tilelayer':continue
        require((l['encoding'],l['compression'])==('base64','gzip'),'unexpected codec')
        raw=base64.b64decode(l['data'],validate=True);uniq.add(raw)
        expected=4*l['width']*l['height'];require(0<=expected<=8*1024*1024,'size')
        z=zlib.decompressobj(31);decoded=z.decompress(raw,expected+1)
        require(z.eof and not z.unused_data and len(decoded)==expected,'gzip length or integrity')
        sizes.append(len(decoded))
for match in re.finditer(rb'"tiledversion"\s*:',m):
    a=m.rfind(b'\0',0,match.start())+1
    obj=json.loads(m[a:m.index(0,match.start())])
    version[obj['tiledversion']]+=1;formats[obj['version']]+=1
    if obj['type']=='map':maps+=1;layers(obj['layers'])
require(len(sizes)==92,'layer count')
require(u32(4612508)==w.info['g0'] and u32(4612196)==378683,'initial memory')
meta={'sha256':w.SHA,'build_text':cstr(420988),'sections':list(w.sections),'std_abi2_names':len(re.findall(rb'NSt3__2\w+E\0',m)),
'cxxabi_names':len(re.findall(rb'N10__cxxabiv1\w+E\0',m)),'initial_g0':w.info['g0'],'initial_break':u32(4612508),
'stack_candidate_bytes':w.info['g0']-6581728,'stack_candidate_inferred':True,
'skia_unique_lines':len(set((r[0],r[1]) for r in rows)),'skia_anchor_rows':len(rows),
'tiled_versions':version,'format_versions':formats,'maps':maps,'gzip_layers':len(sizes),
'unique_compressed_payloads':len(uniq),'inflated_bytes':sum(sizes),'max_inflated_layer':max(sizes)}
(out/'build_info.json').write_text(json.dumps(meta,indent=2)+'\n')
print(json.dumps(meta,ensure_ascii=False))
