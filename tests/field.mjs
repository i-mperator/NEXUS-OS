import { test } from 'node:test'
import assert from 'node:assert/strict'
import { readFileSync as read } from 'node:fs'
import { engine, N, W, H, HEADER } from '../lab/field.mjs'
import { artwork } from '../lab/art.mjs'
const wasm=read('build/echo.wasm')
const vm=engine(wasm)
const histogram=field=>field.reduce((a,x)=>{a[x]++;return a},new Uint32Array(256))
for (let law=0;law<3;law++) {
  for (const end of [1,8,121,240]) test(`reversibility, law ${law}, ${end} ticks`,()=>{
    const target=artwork(law)
    const capsule=vm.encode(target,end,law)
    assert.deepEqual(histogram(target),histogram(vm.field))
    const path=vm.trace(150,92,end)
    const at=Math.floor(end*.61)
    const [x,y]=path[at]
    assert.equal(vm.seek(at)[y*W+x],target[92*W+150])
    assert.deepEqual(vm.trace(x,y,at),path)
    assert.deepEqual(vm.seek(end),target)
    assert.deepEqual(vm.seek(0),capsule.subarray(HEADER))
    assert.deepEqual(vm.decode(capsule),target)
  })
  test('independent source-to-destination scatter, law '+law,()=>{
    const {dx,dy}=new WebAssembly.Instance(new WebAssembly.Module(wasm)).exports
    const target=Uint8Array.from({length:N},(_,i)=>(i*31)^(i>>8))
    vm.encode(target,57,law)
    for (const r of [57,26,8,3,1]) {
      const field=vm.seek(57-r), scatter=new Uint8Array(N), seen=new Set()
      for (let y=0;y<H;y++) for (let x=0;x<W;x++) {
        const a=(x+dx(y,r,law))%W, b=(y+dy(a,r,law))%H
        scatter[b*W+a]=field[y*W+x]
        seen.add(b*W+a)
      }
      assert.equal(seen.size,N)
      assert.deepEqual(vm.seek(58-r),scatter)
    }
  })
}
test('reject corrupt input and impossible seeks',()=>{
  const bytes=read('build/saturn.echo')
  for (const i of [0,4,9,13,16,20,482]) {
    const broken=Uint8Array.from(bytes)
    broken[i]^=31
    assert.throws(()=>engine(wasm).decode(broken))
  }
  assert.throws(()=>engine(wasm).decode(bytes.subarray(1)))
  for (const t of [-1,0.5,NaN,241]) assert.throws(()=>vm.seek(t))
})

import {solve} from '../lab/contracts.mjs'
test('a time letter costs exactly one byte per distinct violated endpoint',()=>{
  const desired=new Uint8Array(N)
  const clauses=[{tick:7,index:121,value:35},{tick:7,index:123,value:42},{tick:3,index:1,value:0}]
  const plan=solve(wasm,desired,20,2,[...clauses,clauses[0]])
  assert.equal(plan.ok,true)
  assert.equal(plan.cost,2)
  assert.equal(plan.result.filter(Boolean).length,2)
  const data=vm.encode(plan.result,20,2,7)
  const fresh=engine(wasm)
  fresh.decode(data)
  assert.equal(fresh.stamp,7)
  for (const c of clauses) assert.equal(fresh.seek(c.tick)[c.index],c.value)
  const fixed={tick:20,index:plan.first.dest,value:0}
  const bad=solve(wasm,desired,20,2,[...clauses,fixed])
  assert.deepEqual(bad,{ok:false,conflict:{a:clauses[0],b:fixed,dest:fixed.index}})
  assert.throws(()=>solve(wasm,desired,20,2,[{...fixed,tick:21}]))
  assert.throws(()=>vm.encode(desired,20,2,20))
})
