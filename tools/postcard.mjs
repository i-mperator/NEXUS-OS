import {readFileSync,writeFileSync} from 'node:fs'
import {liveProgram} from '../build/sdk/core/live.mjs'
import {scorePattern} from '../build/sdk/core/score.mjs'
import {writeCard} from '../build/sdk/core/card.mjs'

const source=name=>readFileSync('examples/'+name+'.nex','utf8')
const window=liveProgram(source('haven'))
window.next()
const track={bpm:90,pattern:scorePattern(source('homeward'))}
const message='Над озером горит маяк. Дорога домой открыта.'
writeFileSync('build/home.nxv',writeCard(window.document,track,message))
