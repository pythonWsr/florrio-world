import {readFileSync} from 'node:fs';
import {createHash} from 'node:crypto';
import {execFileSync} from 'node:child_process';
import assert from 'node:assert/strict';
const bytes=readFileSync(process.argv[2]);
assert.equal(createHash('sha256').update(bytes).digest('hex'),'049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42');
const mod=new WebAssembly.Module(bytes), a=Object.create(null);
for(const x of WebAssembly.Module.imports(mod))a[x.name]=()=>{throw Error(x.name)};
const e=new WebAssembly.Instance(mod,{a}).exports, mem=new DataView(e.Nf.buffer);
const samples=[], expected=[];
let s=7;
for(let i=0;i<1024;i++){
  s=(Math.imul(s,1664525)+1013904223)>>>0;
  const y=i%11===0?0:(s|0)/32768, mode=i%3, wy=[0,-3*y,1,-1][(i>>2)%4], reset=+(i%13===0);
  samples.push([y,mode,wy,reset]);
  if(reset)mem.setFloat64(5773992,0,true);
  // Reference event conversion inferred from the supplied loader. No original JS executed.
  let x=y/175;
  if(wy===0 ? mode===0 : wy===-3*y)x*=3;
  if(mode===1)x/=18;
  if(mode===2)x/=1000;
  e.wg(x);
  expected.push(mem.getFloat64(5773992,true));
}
const native=process.argv[3];
let got;
if(native){
  const input=samples.map(t=>t.join(' ')).join('\n')+'\n';
  got=execFileSync(native,[],{input,encoding:'utf8'}).trim().split(/\s+/).map(Number);
}else{
  const {default:create}=await import('./build/node/wheel.mjs');
  const n=await create();
  got=samples.map(([y,m,w,r])=>{if(r)n._reset_wheel();n._on_wheel(y,m,w);return n._read_wheel()});
}
assert.equal(got.length,expected.length);
got.forEach((x,i)=>assert.equal(x,expected[i],'case '+i));
console.log('PASS',native?'native':'em++',got.length,'wheel events vs original wg, modeled event normalization');
