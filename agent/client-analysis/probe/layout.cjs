// Pinned offline instance. Exercise only the public allocator exports before constructors.
const fs=require('node:fs'),assert=require('node:assert/strict');
const b=fs.readFileSync(process.argv[2]);
assert.equal(require('node:crypto').createHash('sha256').update(b).digest('hex'),'049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42');
const mod=new WebAssembly.Module(b),a=Object.create(null);
for(const x of WebAssembly.Module.imports(mod))a[x.name]=()=>{throw Error('unexpected host call '+x.name)};
const e=new WebAssembly.Instance(mod,{a}).exports;
const read=p=>new DataView(e.Nf.buffer).getUint32(p,true),g0=e.zg();
assert.equal(g0,11824608);assert.equal(read(4612508),g0);
const rows=[];
for(const n of [1,2,8,12,15,16,17,24,32,100,1024,65536]){
    const ptr=e.Qf(n),brk=read(4612508);
    assert.equal(e.zg(),g0);assert(ptr>=g0&&ptr+n<=brk&&ptr%8===0);
    rows.push({n,ptr,brk});
}
assert.equal(rows[0].ptr,11824616);assert.equal(rows[0].brk,11829248);
for(const {ptr} of rows.slice().reverse())e.Pf(ptr);
assert.equal(e.zg(),g0);
console.log(JSON.stringify({initialSP:g0,initialBreak:g0,rows,freed:rows.length},null,2));
