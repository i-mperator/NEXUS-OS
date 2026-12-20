import {readFileSync as read, writeFileSync as write} from 'node:fs'
import {engine,OFFSET} from '../lab/field.mjs'
import assert from 'node:assert/strict'
const vm=engine(read('build/echo.wasm'))
const data=read('build/letter.echo')
assert.ok(read('build/letter.img').subarray(OFFSET,OFFSET+data.length).equals(data),
  'exported image must contain the exact ECHO payload')
write('build/letter-end.bin',vm.decode(data))
assert.equal(vm.stamp,32)
write('build/letter-mid.bin',vm.seek(vm.stamp))
