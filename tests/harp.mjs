import test from 'node:test'
import assert from 'node:assert/strict'
import {readFileSync} from 'node:fs'
import {liveProgram,keys} from '../build/sdk/core/live.mjs'
import {parse} from '../build/sdk/core/frontend.mjs'
import {emitWasm,detachedChannel} from '../build/sdk/core/emit.mjs'

const source=readFileSync('examples/harp.nex','utf8')
const module=new WebAssembly.Module(emitWasm(parse(readFileSync('examples/harmony.nex','utf8'))))
const {chord}=new WebAssembly.Instance(module,{nexus:detachedChannel}).exports
const note=i=>keys.note|(i<<keys.noteShift)
const click=(x,y)=>keys.mouse|(x<<8)|(y<<16)

test('harmony preserves the melody and produces the requested number of voices',()=>{
  const fifths=[64,8,4,2,1,32,16,8]
  for(let n=0;n<8;n++) for(let prev=0;prev<9;prev++) {
    assert.equal(chord(n,0,prev),128>>n)
    assert.equal(chord(n,1,prev),(128>>n)|fifths[n])
    const full=chord(n,2,prev)
    assert.ok(full&(128>>n))
    assert.ok(full&fifths[n])
    assert.equal(full.toString(2).replaceAll('0','').length,3)
    assert.ok(full<=255)
  }
  assert.notEqual(chord(4,2,0),chord(4,2,2))
})

test('the harmony service shuts down after its last valid message or a rejected answer',()=>{
  const messages=[0,0x101,0x204,0xffffffff]
  const answers=[]
  const bindings={recv_or:()=>messages.shift(),send:v=>answers.push(v) && 1}
  const {harmony}=new WebAssembly.Instance(module,{nexus:bindings}).exports
  assert.equal(harmony(0),3)
  assert.deepEqual(answers,[128,72,25])
  assert.equal(messages.length,0)
  const broken=new WebAssembly.Instance(module,{nexus:{recv_or:()=>1,send:()=>0}})
  assert.equal(broken.exports.harmony(0),0)
})

test('a gesture records one chord, loop playback follows the current step, edits are atomic',()=>{
  const sounds=[],bars=[],requests=[]
  let last=8,answer=0
  const scene=liveProgram(source,1,{
    peer:()=>17,
    send(v) {
      requests.push(v)
      answer=chord(v&7,v>>8,last)
      last=v&7
      return 1
    },
    recv_or:()=>answer,
    chime:v=>sounds.push(v) && 1,
    phrase:b=>bars.push(b) && 1
  })
  const frame=(k,step)=>scene.next(k,0,(step<<24)|1)
  frame(0,0)
  frame(keys.action|note(0),2)
  frame(click(149,31),4)
  frame(click(149,33),4)
  frame(click(149,28),4)
  frame(keys.action,6)
  assert.deepEqual(requests,[256,263])
  assert.deepEqual(sounds,[192,9])
  const wanted=new Uint8Array(16)
  wanted[2]=192;wanted[4]=9
  assert.deepEqual(bars.at(-1),wanted)
  for(let step=0;step<16;step++) frame(0,step)
  assert.deepEqual(sounds,[192,9,192,9])
  for(let step=0;step<16;step++) frame(keys.background,step)
  assert.equal(sounds.length,4)
  frame(click(17,89),7)
  wanted[0]=9
  assert.deepEqual(bars.at(-1),wanted)
  frame(click(16+4*8,89),9)
  wanted[4]=0
  assert.deepEqual(bars.at(-1),wanted)
  frame(keys.reset,10)
  assert.ok(!bars.at(-1).some(Boolean))
  frame(keys.enter|note(4),11)
  assert.equal(requests.at(-1),516)
  assert.equal(sounds.at(-1),25)
})

test('solo playing survives loss of a partner, panel and string edges stay within the buffer',()=>{
  const sounds=[]
  const scene=liveProgram(source,1,{chime:v=>sounds.push(v) && 1})
  scene.next()
  for(let n=0;n<8;n++) scene.next(note(n))
  assert.deepEqual(sounds,[128,64,32,16,8,4,2,1])
  for(const x of [0,15,16,143,144,159]) for(const y of [0,81,82,95]) scene.next(click(x,y))
  for(let k=0;k<200;k++) {
    const frame=scene.next(note(k%8)+keys.action,k%16,0xfffffff)
    assert.equal(frame.length,15360)
  }
})
