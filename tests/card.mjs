import test from 'node:test'
import assert from 'node:assert/strict'
import {readFileSync as file} from 'node:fs'
import {crc32 as checksum} from 'node:zlib'
import {liveProgram} from '../build/sdk/core/live.mjs'
import {scorePattern} from '../build/sdk/core/score.mjs'
import {readArt} from '../build/sdk/core/animation.mjs'
import {readScore} from '../build/sdk/core/music.mjs'
import {readCard,writeCard,crc32,CARD_MAX} from '../build/sdk/core/card.mjs'
import {letterPage} from '../vitrazh/letter.mjs'

const sample=file('build/home.nxv')
const picture=liveProgram(file('examples/haven.nex','utf8'))
const track={bpm:90,pattern:scorePattern(file('examples/homeward.nex','utf8'))}
picture.next()
const art=picture.document

test('the original NEX animation and score are the data in both copies of Home',()=>{
  assert.equal(crc32(sample),checksum(sample))
  assert.equal(sample.readUInt32LE(sample.length-4),checksum(sample.subarray(0,-4)))
  const parsed=readCard(sample)
  assert.deepEqual(parsed.art,art)
  assert.deepEqual(parsed.track,track)
  assert.deepEqual(readScore(sample.subarray(3152,3152+537)),track)
  const {frames,colors}=readArt(art)
  assert.deepEqual(colors,picture.inks)
  assert.equal(new Set(frames.map(f=>checksum(f))).size,4)
  for(let i=0;i<4;i++) {
    const image=picture.next(0,0,(i<<26)+1)
    for(let y=0;y<96;y++) for(let x=0;x<160;x++) {
      const color=x<16 || x>=144?0:frames[i][(y>>2)*32+((x-16)>>2)]
      assert.equal(image[160*y+x],color)
    }
  }
  assert.match(parsed.caption,/маяк/)
  assert.ok(file('build/NEXUS-Home.html','utf8').includes(sample.toString('base64')))
  assert.ok(!file('build/Vitrazh.html','utf8').includes(sample.toString('base64')))
})

test('NXV1 round-trips the shortest and largest messages in sliced arrays without aliasing',()=>{
  const little={bpm:180,pattern:track.pattern.slice(0,16)}
  for (const [title,music,n] of [['',little,3198],['✓'.repeat(48),track,CARD_MAX],
    ['Русский — Ёё №1 · «→»',little],['<script>alert("Hi")</script>',track]]) {
    const raw=writeCard(art,music,title)
    if(n) assert.equal(raw.length,n)
    const storage=new Uint8Array(2*CARD_MAX)
    storage.set(raw,13)
    const card=readCard(storage.subarray(13,13+raw.length))
    storage.fill(0)
    assert.deepEqual(card,{art,track:music,caption:title})
    assert.deepEqual(writeCard(card.art,card.track,card.caption),raw)
  }
})

test('NXV1 rejects bad checksums, nested formats, UTF-8, trailing data and hostile lengths',()=>{
  const rejected=raw=>assert.throws(()=>readCard(raw))
  const seal=raw=>{raw.writeUInt32LE(checksum(raw.subarray(0,-4)),raw.length-4);return raw}
  rejected('')
  rejected(sample.subarray(1))
  rejected(sample.subarray(0,-1))
  rejected(Buffer.alloc(CARD_MAX+1))
  rejected(seal(Buffer.concat([sample,Buffer.alloc(1)])))
  for(const i of [1,5,7,9,130,2100,3160,3555,3744,sample.length-1]) {
    const raw=Buffer.from(sample)
    raw[i]^=1
    rejected(raw)
  }
  for (const [at,values] of [[3,[50]],[4,[0xff,255]],[6,[0xff,255]],[8,[0]],[15,[3]],
    [35,[1]],[80,[16]],[3151,[17]],[3155,[49]],[3157,[57]],[3162,[90]],
    [3689,[0]],[3689,[10]],[3689,[192,128]],[3689,[239,187,191]],[3689,[237,160,128]]]) {
    const raw=Buffer.from(sample)
    raw.set(values,at)
    rejected(seal(raw))
  }
  const long=Buffer.from(sample)
  long.fill(65,3689,long.length-4)
  rejected(seal(long))
  for(const caption of ['а'.repeat(49),'\0','\r','⛵','☕','\ufeffhi','\t','\n']) {
    assert.throws(()=>writeCard(art,track,caption))
  }
  assert.throws(()=>letterPage('/*SCRIPT*/','function receive(){}','</script>'))
})
