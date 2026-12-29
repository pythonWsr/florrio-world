// Offline regression fixtures. No JS glue, real host calls, start section or main.
const fs = require('node:fs'), assert = require('node:assert/strict')
const bytes = fs.readFileSync(process.argv[2] || 'client.wasm')
assert.equal(require('node:crypto').createHash('sha256').update(bytes).digest('hex'),
  '049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42')
assert(WebAssembly.validate(bytes))
const mod = new WebAssembly.Module(bytes)
const imports = WebAssembly.Module.imports(mod), exportsList = WebAssembly.Module.exports(mod)
assert.equal(imports.length,362); assert.equal(exportsList.length,49)
const a = Object.create(null), log = []
for(const x of imports){
  assert.equal(x.module,'a'); assert.equal(x.kind,'function')
  a[x.name] = () => {throw Error('unexpected host call '+x.name)}
}
a.Oc = x => { log.push(x); return 123456 }
const e = new WebAssembly.Instance(mod,{a}).exports
const m = new DataView(e.Nf.buffer), t = e.yg
assert.equal(m.byteLength,268435456); assert.equal(t.length,18302)
assert.equal(t.get(0),null);assert.equal(e.Vf,e.tg)
const funcs = new Set()
for(let j=1;j<t.length;j++){assert.equal(typeof t.get(j),'function');funcs.add(t.get(j))}
assert.equal(funcs.size,5834)
assert.equal(e.zg(),11824608)
let seed=123456
function rnd(){seed=(Math.imul(seed,1664525)+1013904223)>>>0;return seed}
const vals=[0,1,15,16,17,0x7fffffff,0x80000000,0xffffffff]
for(let j=0;j<1024;j++){
  const sp=j<64?vals[j>>3]:rnd(), n=j<64?vals[j&7]:rnd()
  e.Ag(sp);assert.equal(e.zg()>>>0,sp)
  const expected=((sp-n)&-16)>>>0
  assert.equal(e.Bg(n)>>>0,expected);assert.equal(e.zg()>>>0,expected)
}
e.Ag(11824608)
console.log('PASS stack 1024 cases')
const read=k=>m.getFloat64(k,true), write=(k,x)=>m.setFloat64(k,x,true)
const acc=5773992, once=6236064
for(const [i,x] of [0,-0,1.25,-1.25,Number.MIN_VALUE,Number.MAX_VALUE,Infinity,-Infinity,NaN].entries()){
  for(const y of [0,-0,1,-1,Number.MAX_VALUE,Infinity,-Infinity,NaN]){
    write(acc,x);e.wg(y);assert(Object.is(read(acc),x+y))
  }
  write(once,37);m.setUint8(once+8,0);e.Sf(x);e.Sf(42)
  assert(Object.is(read(once),x));assert.equal(m.getUint8(once+8),1)
}
console.log('PASS wg 72 cases, Sf 9 repeated-call cases')
const root=4649536,obj=8000000,vt=8000100
const put=(k,x)=>m.setUint32(k,x,true)
assert.equal(e.Wf(),0);assert.equal(log.length,0)
put(root,obj);put(obj,vt);put(vt+24,1479)
assert.equal(e.Wf(),123456);assert.deepEqual(log,[obj])
for(const index of [0,7,t.length]){
  put(vt+24,index);assert.throws(()=>e.Wf(),WebAssembly.RuntimeError)
}
put(root,0xfffffffe);assert.throws(()=>e.Wf(),WebAssembly.RuntimeError)
assert.deepEqual(log,[obj])
console.log('PASS Wf null, synthetic typed callback, 4 traps; no original startup executed')
// Reproduce only the two stores observed at f3395 j2454..2462.
put(4649520,4553960);put(root,4649520)
assert.equal(m.getUint32(4553960+24,true),17083)
const x=8100000,y=8200000,z=8300000
put(5441732,x);put(x,y);put(y+584,z)
for(let mask=0;mask<16;mask++){
  m.setUint8(5440332,mask&1);put(y+576,mask&2);put(z,mask&4?obj:0);put(obj+12,mask&8)
  assert.equal(e.Wf(),+(mask===15))
}
put(5441732,0xfffffffe);m.setUint8(5440332,0);assert.equal(e.Wf(),0)
m.setUint8(5440332,1);assert.throws(()=>e.Wf(),WebAssembly.RuntimeError)
console.log('PASS Wf -> slot 17083: 16 input combinations + 2 short-circuit cases')
