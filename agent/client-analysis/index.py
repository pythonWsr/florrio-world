"""Offline index for one exact client.wasm. Python 3.10+, standard library only."""
import hashlib, sys, struct, sqlite3, json, re
from pathlib import Path
from collections import Counter, defaultdict
SHA='049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42'
def check(v):
    if not v: raise ValueError(f"unexpected format near 0x{p:x}")
def take(n):
    global p
    p+=n
    return b[p-n:p]
def byte():
    global p
    p+=1
    return b[p-1]
def u(signed=False):
    x=k=0
    while True:
        a=byte();x|=(a&127)<<k;k+=7
        if a<128:return x-(1<<k) if signed and a&64 else x
def name():return take(u()).decode()
def offset():
    check(byte()==65);x=u(True);check(byte()==11);return x
def types():return ','.join(ty[byte()] for _ in range(u()))
ty={127:'i32',126:'i64',125:'f32',124:'f64',123:'v128'}
op={}
def group(n,s):op.update(enumerate(s.split(),n))
group(0,'unreachable nop block loop if else')
group(11,'end br br_if br_table return call call_indirect')
group(26,'drop select')
group(32,'local.get local.set local.tee global.get global.set')
group(40,'i32.load i64.load f32.load f64.load i32.load8_s i32.load8_u i32.load16_s i32.load16_u i64.load8_s i64.load8_u i64.load16_s i64.load16_u i64.load32_s i64.load32_u i32.store i64.store f32.store f64.store i32.store8 i32.store16 i64.store8 i64.store16 i64.store32 memory.size memory.grow i32.const i64.const f32.const f64.const')
def numeric(n,t,s):group(n,' '.join(t+'.'+x for x in s.split()))
for n,t in [(69,'i32'),(80,'i64')]:
    numeric(n,t,'eqz eq ne lt_s lt_u gt_s gt_u le_s le_u ge_s ge_u')
    numeric(103 if n==69 else 121,t,'clz ctz popcnt add sub mul div_s div_u rem_s rem_u and or xor shl shr_s shr_u rotl rotr')
for n,t in [(91,'f32'),(97,'f64')]:
    numeric(n,t,'eq ne lt gt le ge')
    numeric(139 if n==91 else 153,t,'abs neg ceil floor trunc nearest sqrt add sub mul div min max copysign')
group(167,'i32.wrap_i64 i32.trunc_f32_s i32.trunc_f32_u i32.trunc_f64_s i32.trunc_f64_u i64.extend_i32_s i64.extend_i32_u i64.trunc_f32_s i64.trunc_f32_u i64.trunc_f64_s i64.trunc_f64_u f32.convert_i32_s f32.convert_i32_u f32.convert_i64_s f32.convert_i64_u f32.demote_f64 f64.convert_i32_s f64.convert_i32_u f64.convert_i64_s f64.convert_i64_u f64.promote_f32 i32.reinterpret_f32 i64.reinterpret_f64 f32.reinterpret_i32 f64.reinterpret_i64 i32.extend8_s i32.extend16_s i64.extend8_s i64.extend16_s i64.extend32_s')
def ins(end):
    depth=0
    while p<end:
        pos=p;c=byte();arg=()
        if c in (2,3,4):arg=(u(True),)
        elif c in (12,13,16,32,33,34,35,36,63,64):arg=(u(),)
        elif c==14:arg=tuple(u() for _ in range(u()+1))
        elif c==17 or 40<=c<=62:arg=(u(),u())
        elif c in (65,66):arg=(u(True),)
        elif c in (67,68):arg=('0x'+take(4 if c==67 else 8)[::-1].hex(),)
        elif c==252:
            sub=u();c=0xfc00+sub
            if sub in (10,11):
                op[c]=('memory.copy','memory.fill')[sub-10];arg=tuple(u() for _ in range(12-sub))
            elif sub<8:op[c]=('i32','i64')[sub//4]+'.trunc_sat_'+('f32','f64')[sub//2%2]+('_s','_u')[sub%2]
        if c not in op:raise ValueError(f'unknown {c:x} at {pos:x} f{fid}')
        if c in (5,11):depth-=1
        yield pos,depth,c,arg
        if c in (2,3,4,5):depth+=1
    check(p==end and depth==-1 and c==11)
def section(n):
    global p
    p=sections[n][0];return u()
def load(path):
    global p,b,fid
    b=Path(path).read_bytes();p=8
    if hashlib.sha256(b).hexdigest()!=SHA:sys.exit('Wrong input SHA-256. No indexing.')
    while p<len(b):
        k=byte();n=u();sections[k]=(p,n);p+=n
    check(p==len(b))
    for _ in range(section(1)):
        check(byte()==96);sigs.append('('+types()+')->('+types()+')')
    for _ in range(section(2)):
        imp[len(ids)]=name()+'.'+name();check(byte()==0);ids.append(u())
    ids.extend(u() for _ in range(section(3)))
    check(section(4)==1 and byte()==112 and byte()==1);info['table']=[u(),u()]
    check(section(5)==1 and byte()==1);info['pages']=[u(),u()]
    check(section(6)==1 and take(2)==bytes([127,1]));info['g0']=offset()
    for _ in range(section(7)):
        nm=name();k=byte();i=u();exports.append((nm,k,i))
    check(section(9)==1 and u()==0);base=offset()
    for j in range(u()):table.append((j+base,u()))
    for j in range(section(11)):
        check(u()==0);a=offset();n=u();data.append((j,a,p,n));take(n)
    check(p==len(b))
    for j in range(section(10)):
        fid=j+len(imp);n=u();start=p;end=p+n
        dec=[(u(),ty[byte()]) for _ in range(u())]
        body[fid]=(start,p,end,dec);p=end
    check(p==sections[10][0]+sections[10][1] and len(ids)==len(body)+len(imp))
def scan(i):
    global p,fid
    fid=i;_,p,end,_=body[i];yield from ins(end)
sections={};imp={};ids=[];exports=[];body={};data=[];sigs=[];table=[];info={}
def graph(edges):
    # Tarjan, components numbered in callee-first order
    sys.setrecursionlimit(40000)
    stack=[];on=set();df={};lo={};cc={};sizes=[]
    def visit(i):
        df[i]=lo[i]=len(df);stack.append(i);on.add(i)
        for t in sorted(edges[i]):
            if t not in df:visit(t);lo[i]=min(lo[i],lo[t])
            elif t in on:lo[i]=min(lo[i],df[t])
        if lo[i]==df[i]:
            n=0
            while True:
                t=stack.pop();on.remove(t);cc[t]=len(sizes);n+=1
                if t==i:break
            sizes.append(n)
    for i in range(len(ids)):
        if i not in df:visit(i)
    live={i for _,k,i in exports if k==0};q=list(live)
    for i in q:
        for t in edges[i]-live:live.add(t);q.append(t)
    info.update(scc=len(sizes),largest_scc=max(sizes),direct_reachable=len(live),reachable_defined=len(live)-len(live&set(imp)))
    return [(cc[i],sizes[cc[i]],i in live,i) for i in range(len(ids))]
def build():
    db=sqlite3.connect(':memory:');db.executescript("""
    create table fn(id integer primary key, type, sig, host, start, pc, end, bytes, locals, scc, size, reachable);
    create table exp(name,kind,id);
    create table tab(slot integer primary key,id,type);
    create table seg(id,addr,file_off,n);
    create table site(src,pc,dst,itype);
    create table lit(src,pc,val);
    create table ops(id,op,n);
    """)
    put=db.executemany
    put("insert into exp values(?,?,?)",exports)
    put("insert into tab values(?,?,?)",[(s,i,ids[i]) for s,i in table])
    put("insert into seg values(?,?,?,?)",data)
    for i,t in enumerate(ids):
        a,h,z,loc=body.get(i,(0,0,0,[]))
        db.execute('insert into fn values(?,?,?,?,?,?,?,?,?,null,null,null)',(i,t,sigs[t],imp.get(i),a,h,z,z-a,json.dumps(loc)))
    edges=defaultdict(set);counts=Counter();depth=0
    for i in body:
        freq=Counter();sites=[];lit=[]
        for pos,d,c,v in scan(i):
            freq[op[c]]+=1;depth=max(depth,d)
            if c==16:edges[i].add(v[0]);sites.append((i,pos,v[0],None))
            elif c==17:check(v[1]==0);sites.append((i,pos,None,v[0]))
            elif c==65:lit.append((i,pos,v[0]))
        counts.update(freq)
        put('insert into site values(?,?,?,?)',sites);put('insert into lit values(?,?,?)',lit)
        put('insert into ops values(?,?,?)',[(i,k,n) for k,n in freq.items()])
    put('update fn set scc=?, size=?,reachable=? where id=?',graph(edges))
    db.executescript("""create index src on site(src);create index dest on site(dst);
    create index litval on lit(val);create index litfn on lit(src);create index top on ops(id);
    create index fi on tab(id);create index ti on tab(type);""")
    info.update(sha256=SHA,sections=sections,types=len(sigs),imports=len(imp),defined=len(body),data_bytes=sum(x[3] for x in data),data_segments=len(data),data_end=max(a+n for _,a,_,n in data),slots=len(table),table_fns=len(set(i for _,i in table)),direct_edges=sum(map(len,edges.values())),max_depth=depth,instructions=sum(counts.values()),opcounts=dict(counts.most_common()))
    check(counts['call']==53640 and counts['call_indirect']==8269)
    with sqlite3.connect(out/'index.tmp') as dst:db.backup(dst)
    (out/'index.tmp').replace(out/'index.sqlite')
    (out/'info.json').write_text(json.dumps(info,indent=2)+'\n')
    for file,sql in [('exports','select e.name,e.kind,e.id,f.sig,f.bytes from exp e left join fn f on e.kind=0 and f.id=e.id'),('imports','select id,host,sig,(select count(*) from site where dst=id) as calls from fn where host is not null'),('functions','select id,type,sig,start,pc,end,bytes,scc,size,reachable from fn where host is null order by scc,id')]:
        cur=db.execute(sql)
        with (out/(file+'.tsv')).open('w') as f:
            print(*(x[0] for x in cur.description),sep='\t',file=f)
            for row in cur:print(*row,sep='\t',file=f)
    print('OK',info['instructions'],'instructions;',info['direct_edges'],'direct edges;',info['largest_scc'],'in largest direct SCC')
def show(i,first,num):
    print('f',i,sigs[ids[i]],imp.get(i,''),'exports',[nm for nm,k,x in exports if not k and x==i])
    if i not in body:return
    print('body, first opcode, end (exclusive), locals',body[i])
    for j,(pos,d,c,v) in enumerate(scan(i)):
        if j<first:continue
        if j>=first+num:break
        arg=' '.join(map(str,v))
        if c in (2,3,4):arg={-64:'',-1:'i32',-2:'i64',-3:'f32',-4:'f64'}.get(v[0],arg)
        if 40<=c<=62:arg=f'offset={v[1]} align={1<<v[0]}'
        if c==16:arg+=f' {imp.get(v[0],"")} {sigs[ids[v[0]]]}'
        if c==17:arg=f'type={v[0]} table={v[1]} {sigs[v[0]]}'
        if c in (67,68):arg+=' '+str(struct.unpack('>f' if c==67 else '>d',bytes.fromhex(v[0][2:]))[0])
        print(f'{j:6} 0x{pos:06x} {d:3} '+('  '*max(0,min(12,d)))+op[c],arg)
def memory():
    m=bytearray(max(a+n for _,a,_,n in data))
    for _,a,o,n in data:m[a:a+n]=b[o:o+n]
    return m
if __name__=='__main__':
    out=Path('out');out.mkdir(exist_ok=True)
    path,cmd,*args=sys.argv[1:];load(path)
    if cmd=='build':build()
    elif cmd=='fn':show(int(args[0]),int(args[1]) if len(args)>1 else 0,int(args[2]) if len(args)>2 else 100)
    elif cmd=='mem':
        a=int(args[0],0);n=int(args[1],0);check(0<=a<=a+n<=4096*65536 and n<=65536)
        v=memory()[a:a+n].ljust(n,b'\0');print(v.hex(' '));print(repr(bytes(v)))
    elif cmd in ('sql','find'):
        db=sqlite3.connect('file:out/index.sqlite?mode=ro',uri=True)
        if cmd=='sql':
            cur=db.execute(args[0]);print(*(x[0] for x in cur.description),sep='\t')
            for row in cur:print(*row,sep='\t')
        else:
            for x in re.finditer(re.escape(args[0].encode()),memory()):
                print(x.start(),'matching i32.const',list(db.execute('select src,pc from lit where val=? limit 16',(x.start(),))))
    else:sys.exit('Use build | fn ID [start count] | sql QUERY | mem ADDR N | find TEXT')
