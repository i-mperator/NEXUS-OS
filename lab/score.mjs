import {W,H} from './field.mjs'
import {artwork} from './art.mjs'
import {solve} from './contracts.mjs'

// A dot is unconstrained. Each other symbol maps to a palette index.
export function compose(binary,score) {
  const {horizon,law,art,stamp=0,colors,layers}=score
  if (![0,1,2].includes(art) || !Array.isArray(layers) || !colors) throw Error('Нужны art, colors и layers')
  if (!Number.isInteger(stamp) || stamp<0 || stamp>=horizon) throw RangeError('Такт паузы')
  const clauses=[]
  for (const [layer,{tick,x,y,scale=1,rows}] of layers.entries()) {
    if (![tick,x,y,scale].every(Number.isInteger) || scale<1 || tick<0 || tick>horizon ||
        x<0 || y<0 || !Array.isArray(rows) || y+rows.length*scale>H) throw RangeError('Слой '+layer)
    for (const [j,line] of rows.entries()) {
      if (typeof line!=='string' || x+line.length*scale>W) throw RangeError('Строка '+j)
      for (const [i,symbol] of [...line].entries()) {
        if (symbol==='.') continue
        if (!Object.hasOwn(colors,symbol)) throw Error('Нет цвета для '+symbol)
        for(let v=0;v<scale;v++) for(let u=0;u<scale;u++) {
          const index=(y+j*scale+v)*W+x+i*scale+u
          clauses.push({layer,tick,index,value:colors[symbol]})
        }
      }
    }
  }
  const plan=solve(binary,artwork(art),horizon,law,clauses)
  return {...plan,clauses}
}
