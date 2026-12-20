import test from 'node:test'
import assert from 'node:assert/strict'
import {readFileSync,writeFileSync} from 'node:fs'
import {execFileSync} from 'node:child_process'
import {liveProgram,keys} from '../build/sdk/core/live.mjs'
import {emitC} from '../build/sdk/core/emit.mjs'
import {parse} from '../build/sdk/core/frontend.mjs'

const source=readFileSync('examples/glass.nex','utf8')
const at=(x,y)=>128|(x<<8)|(y<<16)
const point=(x,y)=>at(x*3+1,y*3+1)
const swatch=i=>at(106+14*(i%4),7+10*Math.floor(i/4))
const tool=i=>at(108+(i%3)*19,50+13*Math.floor(i/3))
const pixel=(f,x,y)=>72+f*768+y*32+x
const frame=(a,f)=>a.slice(72+768*f,72+768*(f+1))

function open(document) {
  const app=liveProgram(source)
  if (document) app.state.set(document)
  app.next()
  return app
}
test('the default NXA1 file, artist palette and tempo modes round-trip without UI state',()=>{
  const app=open()
  const file=app.document
  assert.equal(file.length,3144)
  assert.deepEqual([...file.slice(0,8)],[78,88,65,49,32,24,4,0])
  assert.deepEqual(app.inks,new Uint32Array(file.buffer,8,16))
  assert.ok(file.slice(72).every(v=>v<16))
  assert.equal(new Set([0,1,2,3].map(i=>frame(file,i).join(','))).size,4)
  app.next(swatch(12))
  app.next(keys.enter)
  app.next(keys.right)
  assert.deepEqual(app.document,file)
  for(const mode of [1,2,0]) {
    app.next(tool(5))
    assert.equal(app.document[7],mode)
    assert.deepEqual(open(app.document).document,app.document)
  }
  file[8]=251
  file[3143]=5
  const loaded=open(file)
  assert.equal(loaded.inks[0]&255,251)
  assert.deepEqual(loaded.document,file)
})

test('all colors, picker, mirror, long and reversed lines, duplicate, clear and undo',()=>{
  const app=open()
  app.next(keys.reset)
  assert.ok(frame(app.document,0).every(v=>!v))
  for(let i=0;i<16;i++) {
    app.next(swatch(i))
    app.next(point(i,0))
    assert.equal(app.document[pixel(0,i,0)],i)
  }
  app.next(tool(0))
  const before=app.document
  app.next(point(12,0))
  assert.deepEqual(app.document,before)
  app.next(tool(1))
  app.next(point(5,1))
  app.next(point(5,23)|keys.drag)
  for(let y=1;y<24;y++) for(let x=0;x<32;x++)
    assert.equal(app.document[pixel(0,x,y)],x===5 || x===26?12:0)
  const stroke=app.document
  app.next(keys.undo)
  assert.deepEqual(app.document,before)
  app.next(tool(3))
  assert.deepEqual(app.document,stroke)
  app.next(keys.enter)
  app.next(keys.duplicate)
  assert.deepEqual(frame(app.document,1),frame(stroke,0))
  app.next(keys.undo)
  assert.deepEqual(app.document,stroke)
  app.next(tool(4))
  app.next(swatch(15))
  app.next(point(31,23))
  app.next(point(0,0)|keys.drag)
  assert.equal(frame(app.document,1).filter(v=>v===15).length,32)
  for(let i=0;i<32;i++)
    assert.equal(app.document[pixel(1,31-i,23-Math.trunc(i*23/31))],15)
  app.next(tool(2))
  assert.deepEqual(frame(app.document,1),frame(app.document,2))
  app.next(at(127,90))
  app.next(point(31,23))
  assert.equal(app.document[3143],15)
  const restored=open(app.document)
  assert.deepEqual(restored.document,app.document)
  for(const n of [0,1,2,3,4,5,6,7]) {
    restored.next(keys.note|(n<<26))
    restored.next(point(n,0))
    assert.equal(restored.document[pixel(0,n,0)],2*n)
  }
})

test('music clock selects all four full frames, silent clock advances, background preserves the drawing',()=>{
  const app=open()
  const doc=app.document
  function match(pixels,n) {
    for(let y=0;y<96;y++) for(let x=0;x<160;x++) {
      const expected=x<16 || x>=144?0:doc[pixel(n,(x-16)>>2,y>>2)]
      assert.equal(pixels[y*160+x],expected)
    }
  }
  for(const k of [keys.background,keys.action]) {
    for(let j=0;j<16;j++) {
      const event=k===keys.action && j!==0?0:k
      match(app.next(event,0,(j<<24)+3),j>>2)
    }
  }
  for(let i=0;i<34;i++) {
    const screen=app.next()
    if (i>=19) match(screen,Math.floor((app.frames-1)/6)%4)
  }
  assert.deepEqual(app.document,doc)
})

test('Wasm and generated C11 agree on all frames and the last edited document',()=>{
  const inputs=[0,keys.right,tool(4),swatch(13),keys.enter,point(1,2),point(14,22)|keys.drag,
    keys.undo,keys.undo,tool(2),keys.left,tool(0),point(1,2),point(15,9),tool(5),keys.action,
    ...Array(25).fill(keys.background)]
  const app=liveProgram(source)
  const expected=Buffer.concat([...inputs.map(k=>Buffer.from(app.next(k))),Buffer.from(app.document)])
  writeFileSync('build/glass.c',emitC(parse(source))+`
    #include <stdio.h>
    static uint8_t bytes[20480],doc[3144];
    _Bool nx_offer(const uint8_t *p,uint32_t n) {
        if(n!=3144)return 0;
        memcpy(doc,p,n);
        return 1;
    }
    int main(void) {
        uint32_t keys[]={${inputs.map(k=>(k>>>0)+'u').join(',')}};
        for(uint32_t t=0;t<sizeof keys/sizeof *keys;t++){
            if(nex_draw(bytes,keys[t],t,0,0,0))return 1;
            fwrite(bytes,1,15360,stdout);
        }
        fwrite(doc,1,3144,stdout);
        return 0;
    }
  `)
  execFileSync('gcc',['-O2','-std=c11','-DNEX_OFFER','-fsanitize=undefined','-fno-sanitize-recover=all',
                      'build/glass.c','-o','build/glass-c'])
  const data=execFileSync('build/glass-c')
  assert.equal(data.compare(expected),0)
})
