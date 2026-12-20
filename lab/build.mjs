import {readFileSync as read, writeFileSync as save} from 'node:fs'
import {engine, bootImage, OFFSET} from './field.mjs'
import {artwork,palette} from './art.mjs'

if (process.argv[2]==='palette') {
  save('build/palette.h','static const unsigned char palette[] = {'+palette.flat().join(',')+'};\n')
} else {
  const boot=read('build/boot.bin'), kernel=read('build/kernel.bin')
  if (boot.length!==512 || kernel.length>32768) throw Error('Boot geometry')
  const base=new Uint8Array(OFFSET)
  base.set(boot)
  base.set(kernel,512)
  save('build/base.bin',base)
  const vm=engine(read('build/echo.wasm'))
  const target=artwork(0)
  const capsule=vm.encode(target,120,0)
  save('build/saturn.echo',capsule)
  save('build/target.bin',target)
  save('build/nexus.img',bootImage(base,capsule))
  console.log('NEXUS / ECHO · seed '+vm.sum().toString(16))
  vm.seek(120)
  if (!target.every((v,i)=>v===vm.field[i])) throw Error('Reverse mismatch')
  console.log('NEXUS / ECHO · focus '+vm.sum().toString(16))
}
