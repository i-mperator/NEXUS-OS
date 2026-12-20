import {test} from 'node:test'
import assert from 'node:assert/strict'
import {readFileSync as file} from 'node:fs'
import {engine,OFFSET} from '../lab/field.mjs'
import {compose} from '../lab/score.mjs'
const wasm=file('build/echo.wasm')
const scenario=JSON.parse(file('examples/signal.json'))
test('first signal fulfils all assignments from the boot sector payload',()=>{
  const vm=engine(wasm)
  const plan=compose(wasm,scenario)
  assert.equal(plan.cost,5002)
  const field=vm.decode(file('build/signal.img').subarray(OFFSET,OFFSET+61464))
  assert.deepEqual(field,plan.result)
  for(const c of plan.clauses) assert.equal(vm.seek(c.tick)[c.index],c.value)
})
test('conflict in distinct frames identifies two incompatible obligations',()=>{
  const plan=compose(wasm,JSON.parse(file('examples/conflict.json')))
  assert.equal(plan.ok,false)
  assert.equal(plan.conflict.dest,319)
  assert.equal(plan.conflict.a.index,0)
  assert.equal(plan.conflict.b.index,319)
})
test('bad stencil is rejected',()=>{
  for(const row of [{x:-1},{scale:0},{y:192},{tick:200},{rows:['X']}]) {
    const layers=[{...scenario.layers[0],...row}]
    assert.throws(()=>compose(wasm,{...scenario,layers}))
  }
})
