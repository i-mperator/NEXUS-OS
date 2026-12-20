import {W,H,N} from './field.mjs'

// Project sparse requirements onto their final addresses. Each address has
// exactly one ancestor at every tick because each shear is a permutation.
export function solve(binary, preferred, end, law, clauses) {
  if (!(preferred instanceof Uint8Array) || preferred.length!==N) throw RangeError('Размер цели')
  if (!Number.isInteger(end) || end<1 || end>240 || ![0,1,2].includes(law)) throw RangeError('Закон или горизонт')
  const {dx,dy}=new WebAssembly.Instance(new WebAssembly.Module(binary)).exports
  const result=preferred.slice()
  const owners=new Map()
  let cost=0, first=null
  for (const clause of clauses) {
    const {tick,index,value}=clause
    if (![tick,index,value].every(Number.isInteger) || tick<0 || tick>end || index<0 || index>=N || value<0 || value>255)
      throw RangeError('Некорректное условие')
    let x=index%W,y=Math.floor(index/W)
    for (let r=end-tick;r>0;r--) {
      x=(x+dx(y,r,law))%W
      y=(y+dy(x,r,law))%H
    }
    const dest=y*W+x
    const owner=owners.get(dest)
    if (owner && owner.value!==value)
      return {ok:false,conflict:{a:owner,b:clause,dest}}
    owners.set(dest,clause)
    if (result[dest]!==value) {
      cost++
      first??={clause,dest,old:preferred[dest]}
      result[dest]=value
    }
  }
  return {ok:true,result,cost,first}
}
