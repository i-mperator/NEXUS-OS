import {W,H,N} from '../build/sdk/profiles/raster.mjs'
export {W,H,N}
export const HEADER=24, OFFSET=65*512, VERSION=1, MAGIC=0x4f484345

function headerSum(bytes) {
  let a=0, b=0
  for (let i=0;i<HEADER;i++) {
    if (i===14 || i===15) continue
    a=(a+bytes[i])%255
    b=(b+a)%255
  }
  return (b<<8)|a
}

// All three hosts share this binary format. It contains no executable code.
export function engine(binary) {
  const wasm=new WebAssembly.Instance(new WebAssembly.Module(binary)).exports
  const field=new Uint8Array(wasm.$memory.buffer,0,N)
  let t=0, horizon=0, law=0, stamp=0
  function move(back) {
    if (back ? t===0 : t===horizon) return
    wasm.step(0,N,horizon-t+Number(back),law,Number(back))
    t+=back ? -1 : 1
  }
  function seek(tick) {
    if (!Number.isInteger(tick) || tick<0 || tick>horizon) throw RangeError('Такт вне диапазона')
    while (t<tick) move(false)
    while (t>tick) move(true)
    return field
  }
  function setup(end, rule, mark) {
    if (!Number.isInteger(mark) || mark<0 || mark>=end) throw RangeError("Такт послания")
    stamp=mark
    if (!Number.isInteger(end) || end<1 || end>240 || ![0,1,2].includes(rule))
      throw RangeError('Неверные параметры опыта')
    horizon=end
    law=rule
  }
  const sum=()=>wasm.checksum(0)>>>0
  function encode(target,end,rule,mark=0) {
    if (!(target instanceof Uint8Array) || target.length!==N) throw RangeError('Размер поля')
    setup(end,rule,mark)
    t=end
    field.set(target)
    const result=new Uint8Array(N+HEADER)
    const targetSum=sum()
    seek(0)
    const view=new DataView(result.buffer)
    ;[MAGIC,VERSION,end,rule+(mark<<8),sum(),targetSum].forEach((value,i)=>view.setUint32(i*4,value,true))
    view.setUint16(14,headerSum(result),true)
    result.set(field,HEADER)
    return result
  }
  function decode(bytes) {
    if (bytes.length!==N+HEADER) throw Error('Неверный размер капсулы')
    const view=new DataView(bytes.buffer,bytes.byteOffset,bytes.byteLength)
    const at=i=>view.getUint32(i*4,true)
    if (at(0)!==MAGIC || at(1)!==VERSION) throw Error('Неизвестный формат ECHO')
    if (view.getUint16(14,true)!==headerSum(bytes)) throw Error('Повреждён заголовок')
    setup(at(2),bytes[12],bytes[13])
    t=0
    field.set(bytes.subarray(HEADER))
    if (sum()!==at(4)) throw Error('Повреждён исходный кадр')
    seek(horizon)
    if (sum()!==at(5)) throw Error('Результат не совпал с контрольной суммой')
    return field.slice()
  }
  // Follow exactly one particle independently of the rest of the field.
  function trace(x,y,tick) {
    const path=[]
    for (let i=tick;i>0;i--) {
      const r=horizon-i+1
      y=(y+H-wasm.dy(x,r,law))%H
      x=(x+W-wasm.dx(y,r,law))%W
    }
    for (let i=0;i<=horizon;i++) {
      path.push([x,y])
      x=(x+wasm.dx(y,horizon-i,law))%W
      y=(y+wasm.dy(x,horizon-i,law))%H
    }
    return path
  }
  return {field,seek,encode,decode,trace,sum,get t(){return t},get horizon(){return horizon},get law(){return law},get stamp(){return stamp}}
}

export function bootImage(base,bytes) {
  if (base.length!==OFFSET || bytes.length!==N+HEADER) throw Error('Неверная разметка')
  const image=new Uint8Array(1024*1024)
  image.set(base)
  image.set(bytes,OFFSET)
  return image
}
