import {readFileSync as file,writeFileSync as write} from 'node:fs'
const read=path=>file(path,'utf8')
const source=read('examples/echo.nex')
const base64=path=>JSON.stringify(file(path).toString('base64'))
const script=[
  'const BINARY='+base64('build/echo.wasm'),
  'const BASE='+base64('build/base.bin'),
  'const SOURCE='+JSON.stringify(source),
  'const LENS='+JSON.stringify(read('build/sdk/examples/lens.nex')),
  'const SCORE='+read('examples/signal.json'),
  ...['build/sdk/profiles/raster.mjs','lab/field.mjs','lab/art.mjs','lab/contracts.mjs','lab/score.mjs','build/sdk/core/frontend.mjs','build/sdk/core/emit.mjs','build/sdk/core/raster.mjs','build/sdk/core/elf.mjs','studio/app.mjs'].map(path=>
    read(path).replace(/^import .*$/gm,'').replace(/^export \{.*\}$/gm,'').replace(/^export /gm,''))
].join(';\n').replace(/<\/script/gi,'<\\/script')
write('ECHO.html',read('studio/index.html')
  .replace('/*STYLE*/',()=>read('studio/theme.css'))
  .replace('/*SCRIPT*/',()=>script))
