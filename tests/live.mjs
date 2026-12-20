import assert from 'node:assert/strict'
import test from 'node:test'
import {liveProgram,keys,WIDTH,HEIGHT} from '../build/sdk/core/live.mjs'
const entry='fn paint(p:buf,x:u32,y:u32,t:u32)->u32 {return read(p,4095)+x+y*t;}'

test('interactive NEX buffer, seed, event mask, row order and stop',()=>{
  const game=liveProgram(`
    fn page(p:buf)->buf {return p;}
    fn update(p:buf,k:u32,t:u32,s:u32)->u32 {
        if t==2 {return 1;}
        write(page(p),4095,s+read(p,4095)+k);
        return 0;
    }
  `+entry,258)
  assert.equal(game.next()[0],2)
  const b=game.next(keys.action)
  assert.equal(b.length,WIDTH*HEIGHT)
  assert.equal(game.state[4095],20)
  assert.equal(b[WIDTH*20+31],71)
  assert.equal(game.next(),null)
  assert.equal(game.next(),null)
  assert.equal(game.frames,2)
})
test('interactive NEX guards both ends of a buffer before evaluating the stored value',()=>{
  for (const body of ['return read(p,4096);','write(p,0-1,change(p));return 0;']) {
    const game=liveProgram('fn change(p:buf)->u32 {write(p,0,77);return 1;}'+
      'fn update(p:buf,k:u32,t:u32)->u32 {'+body+'}'+entry)
    assert.throws(()=>game.next(),WebAssembly.RuntimeError)
    assert.equal(game.state[0],0)
  }
})
test('interactive NEX rejects missing or mistyped entry points',()=>{
  assert.throws(()=>liveProgram(entry),/update/)
  assert.throws(()=>liveProgram('fn update(p:u32,k:u32,t:u32)->u32 {return 0;}'+entry),/update/)
  assert.throws(()=>liveProgram('fn update(p:buf,k:u32,t:u32)->u32 {return 0;}'),/paint/)
})

import {readFileSync} from 'node:fs'
const dunes=readFileSync('examples/dunes.nex','utf8')
test('Dunes conserves water and sand with the nozzle closed',()=>{
  const game=liveProgram(dunes,5)
  const count=()=>{
    const tally=[0,0,0,0]
    for (const cell of game.state.subarray(0,3840)) {
      if (cell>3) assert.fail('unresolved displaced water')
      tally[cell]++
    }
    return tally
  }
  game.next()
  const initial=count()
  for (let i=0;i<90;i++) game.next()
  const full=count()
  assert.equal(full[1],initial[1])
  assert.ok(full[2]>initial[2]+100)
  assert.equal(full[3],initial[3])
  game.next(keys.action)
  for(let i=0;i<128;i++) {
    game.next()
    assert.deepEqual(count(),full)
  }
  game.next(keys.reset)
  assert.deepEqual(count(),initial)
})
test('Dunes: all four brush swatches, clamped walls and deterministic reset',()=>{
  const game=liveProgram(dunes,42)
  game.next()
  const first=game.state.slice()
  const click=(x,y)=>game.next(keys.mouse|(x<<8)|(y<<16))
  for (const [j,tool] of [2,1,0,3].entries()) {
    click(6+8*j,6)
    assert.equal(game.state[4002],tool)
  }
  click(0,0)
  assert.equal(game.state[4000],2)
  assert.equal(game.state[4001],1)
  click(159,95)
  assert.equal(game.state[4000],77)
  assert.equal(game.state[4001],45)
  for(let i=0;i<48;i++) {
    assert.equal(game.state[80*i],3)
    assert.equal(game.state[80*i+79],3)
  }
  game.next(keys.reset)
  assert.deepEqual(game.state,first)
})

test('interactive scene receives held directions separately from press events',()=>{
  const game=liveProgram(`
    fn update(p:buf,k:u32,t:u32,seed:u32,held:u32)->u32 {
      write(p,0,k+held*16+seed);
      return 0;
    }
    fn paint(p:buf,x:u32,y:u32,t:u32)->u32 {return read(p,0);}
  `,1)
  assert.equal(game.next(2,6)[0],99)
  assert.equal(game.next(0,6)[0],97)
  assert.equal(game.next(0,16)[0],1)
})

const beacons=readFileSync('examples/beacons.nex','utf8')
test('Beacons: tour reaches all three towers once and yields control on steering',()=>{
  const game=liveProgram(beacons,1)
  let reached=0
  for (let i=0;i<438;i++) {
    game.next()
    const [x,y,a,,lights]=game.state
    assert.ok(x>=16 && x<240 && y>=16 && y<240 && a<64)
    assert.equal(game.state[16+(x>>4)+16*(y>>4)],0)
    assert.ok(lights===reached || lights===reached+1)
    reached=lights
  }
  assert.equal(reached,3)
  for(const id of [55,141,215]) assert.equal(game.state[16+id],5)
  assert.deepEqual([...game.state.slice(0,8)],[34,136,0,0,3,0,0,0])
  game.next(keys.enter)
  assert.equal(game.state[4],0)
  assert.ok(game.state[6]>0)
  game.next(0,keys.right)
  assert.equal(game.state[6],0)
  assert.equal(game.state[2],1)
  game.next(keys.action)
  assert.equal(game.state[3],1)
  game.next(keys.reset)
  assert.deepEqual([...game.state.slice(0,8)],[34,136,0,0,0,0,0,0])
})

test('Beacons: rays and collision checks stay in bounds for all 64 orientations',()=>{
  const game=liveProgram(beacons)
  game.next()
  for (let i=0;i<64;i++) {
    game.state[0]=16
    game.state[1]=16
    game.state.fill(0,800,1600)
    game.next(0,keys.right|keys.up)
    const [x,y]=game.state
    assert.ok(x>=16 && y>=16)
    for (let x=0;x<160;x++) assert.ok(game.state[801+5*x]>0)
  }
})

const pulse=readFileSync('examples/pulse.nex','utf8')
test('Pulse: each note changes a distinct ring and decays when playback stops',()=>{
  const dark=liveProgram(pulse)
  const plain=dark.next().slice()
  const changed=[]
  for(let i=0;i<8;i++) {
    const app=liveProgram(pulse)
    const bright=app.next(0,0,(13<<24)|(7<<(3*i)))
    assert.equal(app.state[i],28)
    assert.equal(app.state[9],13)
    assert.notDeepEqual(bright,plain)
    const pixels=bright.slice()
    for (const prior of changed) assert.notDeepEqual(pixels,prior)
    changed.push(pixels)
    for (let j=0;j<15;j++) app.next()
    assert.equal(app.state[i],0)
  }
})
test('background mode removes the map, game indicators and drawing tools',()=>{
  const game=liveProgram(beacons,0)
  game.next(keys.action)
  const shown=game.next().slice()
  const hidden=game.next(keys.background).slice()
  assert.notDeepEqual(shown,hidden)
  const plain=liveProgram(beacons,0)
  plain.next()
  plain.next()
  const scene=plain.next()
  assert.deepEqual(scene.slice(160*23,160*24),hidden.slice(160*23,160*24))
  const a=liveProgram(dunes,5),b=liveProgram(dunes,5)
  assert.notDeepEqual(a.next(keys.background),b.next())
})
