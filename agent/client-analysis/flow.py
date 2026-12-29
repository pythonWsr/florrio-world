"""Lexical control regions and explicit targets, not a full dataflow solver."""
import index as w
import sys
from pathlib import Path
from bisect import bisect_left
w.load(sys.argv[1]);i=int(sys.argv[2])
out=Path('out')/f'f{i}';out.mkdir(parents=True,exist_ok=True)
stack=[-1];blocks={-1:['func',None,None,None,None]};pc=[];branches=[];calls=[]
for j,(a,d,c,v) in enumerate(w.scan(i)):
    pc.append(a)
    if c in (2,3,4):
        blocks[j]=[w.op[c],stack[-1],None,None,{-64:'void',-1:'i32',-2:'i64',-3:'f32',-4:'f64'}[v[0]]]
        stack.append(j)
    elif c==5:blocks[stack[-1]][2]=j
    elif c==11:blocks[stack.pop()][3]=j
    elif c in (12,13,14):branches.append((j,w.op[c],[stack[-1-x] for x in v]))
    elif c==15:branches.append((j,'return',[-1]))
    elif c in (16,17):calls.append(j)
if stack:raise ValueError('unclosed region')
def target(label):
    k,_,_,end,_=blocks[label]
    return 'exit' if label==-1 else (label+1 if k=='loop' else end+1)
with (out/'regions.tsv').open('w') as f:
    print('open','op','parent','else','end','result','branch_to','ops','calls',sep='\t',file=f)
    for j,(k,up,alt,end,t) in blocks.items():
        print(j,k,up,alt,end,t,target(j),end-max(j,0)+1,bisect_left(calls,end)-bisect_left(calls,j),sep='\t',file=f)
        if k=='if':branches.append((j,'if_false',[alt+1 if alt is not None else end+1]))
        if alt is not None:branches.append((alt,'skip_else',[end+1]))
with (out/'branches.tsv').open('w') as f:
    print('j','pc','op','targets',sep='\t',file=f)
    for j,k,labels in sorted(branches):
        dest=labels if k in ('if_false','skip_else') else [target(t) for t in labels]
        print(j,hex(pc[j]),k,','.join(map(str,dest)),sep='\t',file=f)
print(out,len(pc),'ops',len(blocks)-1,'regions',len(branches),'control sites')
if len(sys.argv)>3:
    arg=sys.argv[3];j=bisect_left(pc,int(arg,16)) if arg.startswith('0x') else int(arg)
    if not 0<=j<len(pc):sys.exit('out of range')
    print('focus',j,hex(pc[j]),'enclosing labels',[t for t,row in blocks.items() if t<j<=row[3]])
    w.show(i,max(0,j-16),36)
