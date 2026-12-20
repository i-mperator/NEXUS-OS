import {readFileSync as file,writeFileSync as write} from 'node:fs'
import {engine,bootImage} from './field.mjs'
import {compose} from './score.mjs'

const [input,prefix]=process.argv.slice(2)
try {
  if (!input || !prefix) throw Error('node lab/compose.mjs scenario.json build/output')
  const score=JSON.parse(file(input))
  const binary=file('build/echo.wasm')
  const plan=compose(binary,score)
  if (!plan.ok) {
    console.error(JSON.stringify(plan.conflict,null,2))
    process.exitCode=2
  } else {
    const vm=engine(binary)
    const bytes=vm.encode(plan.result,score.horizon,score.law,score.stamp)
    // Check each promised sample by actual forward execution before exporting.
    for (const c of plan.clauses.sort((a,b)=>a.tick-b.tick)) {
      if (vm.seek(c.tick)[c.index]!==c.value) throw Error('Не выполнено условие слоя '+c.layer)
    }
    if (!vm.seek(score.horizon).every((v,i)=>v===plan.result[i])) throw Error('Ошибка финала')
    const disk=bootImage(file('build/base.bin'),bytes)
    write(prefix+'.echo',bytes)
    write(prefix+'.img',disk)
    console.log(JSON.stringify({constraints:plan.clauses.length,changed:plan.cost,first:plan.first}))
  }
} catch(e) {
  console.error(e.message)
  process.exitCode=1
}
