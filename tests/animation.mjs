import test from 'node:test'
import assert from 'node:assert/strict'
import {readFileSync as file} from 'node:fs'
import {readArt,animationGif} from '../build/sdk/core/animation.mjs'
import {keys,liveTree,DRAW_SIZE} from '../build/sdk/core/live.mjs'
import {emitWasm} from '../build/sdk/core/emit.mjs'
import {glassEditor} from '../vitrazh/engine.mjs'

const tree=liveTree(file('examples/glass.nex','utf8'))
const module=new WebAssembly.Module(emitWasm(tree,{bufferSize:DRAW_SIZE}))
const original=glassEditor(module).art.data

test('offline image editor delegates every tool and all four playback frames to the live module',()=>{
  const edit=glassEditor(module,original)
  assert.deepEqual(edit.pixels,edit.art.frames[0])
  assert.equal(edit.waiting,true)
  edit.input(keys.reset)
  for(let i=0;i<16;i++) {
    edit.color(i)
    assert.equal(edit.tool.ink,i)
    edit.point(i,0)
    assert.equal(edit.pixels[i],i)
  }
  edit.picker()
  assert.equal(edit.tool.pick,true)
  edit.point(3,0)
  assert.equal(edit.tool.ink,3)
  assert.equal(edit.tool.pick,false)
  edit.input(keys.enter)
  assert.equal(edit.tool.mirror,true)
  edit.point(1,1)
  edit.point(1,23,true)
  assert.equal(edit.pixels.filter(x=>x===3).length,47)
  edit.input(keys.duplicate)
  assert.deepEqual(edit.art.frames[0],edit.art.frames[1])
  assert.equal(edit.tool.frame,1)
  edit.input(keys.undo)
  assert.deepEqual(edit.art.frames[1],readArt(original).frames[1])
  assert.equal(edit.tool.undo,true)
  const doc=edit.art
  for(let i=0;i<4;i++) {
    edit.frame(i)
    assert.equal(edit.tool.frame,i)
    assert.deepEqual(edit.pixels,edit.art.frames[i])
  }
  edit.input(keys.action)
  assert.equal(edit.waiting,false)
  for(let i=0;i<4;i++) {
    edit.input(0,(i<<26)|1)
    assert.equal(edit.tool.shown,i)
    assert.deepEqual(edit.pixels,edit.art.frames[i])
  }
  edit.edit()
  assert.equal(edit.art,doc)
  assert.equal(edit.waiting,true)
})

test('strict NXA1 layout, isolated input and complete looping GIF at supported scales',()=>{
  for (const [pos,value] of [[0,0],[4,24],[6,5],[7,3],[11,1],[71,255],[72,16],[3143,66]]) {
    const bad=original.slice()
    bad[pos]=value
    assert.throws(()=>glassEditor(module,bad),SyntaxError)
    assert.throws(()=>animationGif(bad),SyntaxError)
  }
  assert.throws(()=>readArt(original.subarray(1)))
  assert.throws(()=>animationGif(original,104,33))
  const copy=Buffer.from(original)
  const decoded=readArt(copy)
  copy.fill(0)
  assert.deepEqual(decoded.data,original)
  for(const scale of [1,20,32]) {
    const gif=Buffer.from(animationGif(original,104,scale))
    assert.equal(gif.subarray(0,6).toString(),'GIF89a')
    assert.equal(gif.readUInt16LE(6),32*scale)
    assert.equal(gif.readUInt16LE(8),24*scale)
    assert.ok(gif.includes('NETSCAPE2.0'))
    assert.equal(gif.at(-1),59)
  }
})
