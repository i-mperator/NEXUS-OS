import {readFileSync as file,writeFileSync as save} from 'node:fs'
import {execFileSync as exec} from 'node:child_process'
import {cpus,arch,release,totalmem} from 'node:os'
import {engine, HEADER} from './field.mjs'
import {artwork} from './art.mjs'

const run=(cmd,...args)=>exec(cmd,args,{encoding:'utf8'}).trim()
const vm=engine(file('build/echo.wasm'))
const report={
  experiment:'echo-01', version:1, date:new Date().toISOString(),
  hypothesis:'Two NEX shears have lower warm median latency than a direct C scatter on this field.',
  environment:{cpu:cpus()[0].model,logical:cpus().length,ram:totalmem(),arch:arch(),kernel:release(),
    node:process.version,gcc:run('gcc','--version').split('\n')[0],compiler:'NEX '+JSON.parse(file('nex.lock','utf8')).version+' via gcc -O3 -std=c11'},
  files:Object.fromEntries(['examples/echo.nex','lab/bench.c','lab/bench.mjs','lab/art.mjs','lab/field.mjs',
    'build/sdk/core/frontend.mjs','build/sdk/core/emit.mjs','build/sdk/nexc','nex.lock','Makefile'].map(f=>[f,file(f,'utf8')])),
  command:'make bench', horizon:120, methods:['direct C scatter (baseline)','NEX two-pass transpose'],
  metric:'CLOCK_MONOTONIC ns per 120 forward ticks. Excludes copies, checks and output.',
  protocol:'First pair reported separately, then 11 pairs alternating order. memcmp against target after each run.',
  limitations:['Single host and fixed grid','Not pinned, shared system','Not a language comparison','Velocity functions shared'],
  knownErrors:[], trials:[]
}
const steps=report.horizon
for (const law of [0,1,2]) {
  const target=artwork(law)
  const capsule=vm.encode(target,steps,law)
  const input=Buffer.concat([Buffer.from(law+' '+steps+'\n'),capsule.subarray(HEADER),target])
  const rows=exec('build/bench',{input,encoding:'utf8'}).trim().split('\n')
  const trial={law,art:law,seedSum:vm.sum(),targetSum:vm.seek(steps)&&vm.sum(),verified:rows.length}
  if (rows.length!==24) throw Error('missing rows')
  for (const key of ['direct','nex']) {
    const [first,...raw]=rows.map(x=>x.split(' ')).filter(x=>x[1]===key).map(x=>Number(x[2]))
    const sorted=raw.slice().sort((x,y)=>x-y)
    trial[key]={first,raw,min:sorted[0],median:sorted[5],max:sorted[10]}
  }
  trial.supported=trial.nex.median<trial.direct.median
  console.log('law',law,'| direct',trial.direct.median/1e6,'ms | nex',trial.nex.median/1e6,'ms | verified',trial.verified)
  report.trials.push(trial)
}
save('build/results.json',JSON.stringify(report,null,2)+'\n')
