import {W,H,N,palette} from '../build/sdk/profiles/raster.mjs'
export {palette}

const {sin,cos,sqrt,abs,hypot,atan2,exp,PI,max,min}=Math
const cool=v=>min(127,max(0,Math.round(v)))
const warm=v=>min(255,max(128,Math.round(128+v)))
function random(seed) {
  return ()=>((seed=(Math.imul(seed,1664525)+1013904223)>>>0)/4294967296)
}

function rings(x,y,rand) {
  const u=x*.954-y*.30, v=x*.30+y*.954
  const r=hypot(u,v*4.2)
  const d=hypot(u,v)
  const noise=rand()-.5
  let c=0
  if (d<60) {
    const z=sqrt(3600-d*d)
    const line=v-z*.23+sin(u*.22+v*.49)*.6
    const bands=sin(line*.28)*8+cos(line*1.3)*5+sin(line*4)*6+sin(line*.64)*9
    const light=(-u*.62-v*.72+z*.32)/60
    const rim=exp((d-60)*.55)
    const shadow=v>0 && v<10 && u<15 ? .35 : 1
    if (light+noise*.1>0) {
      c=warm((13+light*82+bands+rim*40+noise*37)*shadow)
    } else c=cool(5+rim*64+max(0,18+light*35)+noise*11+bands*.22)
    if (v>23 && v<28 && light>.05) c=cool(10+light*75+noise*17)
  } else if (d<72) c=warm(max(0,60*exp((60-d)/3)+noise*7))
  if (d<72 && d>60 && rand()>(72-d)/12*.78) c=0
  if ((d>=60 || v>0) && r>72 && r<140) {
    const a=sin(r*2.7)*11+sin(r*.65)*16+cos(r*.23)*10
    const eclipse=u>0 && v<0 && v>-13
    let l=72+a+noise*68
    if (r<81 || r>128) l-=36
    if (r>109 && r<115 || r>122 && r<124) l-=80
    if (l>5) c=eclipse ? cool(l*.32) : r>114 || r<80 ? cool(l+10) : warm(l+12)
  }
  for (const [px,py,size] of [[-98,-47,6],[103,36,9],[64,-66,2.7]]) {
    const md=hypot(x-px,y-py)
    if (md<size) c=cool(38-((x-px)*.74+(y-py)*.73)/size*90+noise*25)
  }
  return c
}

function wings(x,y,rand) {
  x=abs(x)
  const r=hypot(x,y), a=atan2(y,x)
  const size=80+22*cos(4*a+2)+11*cos(2*a+1)-40*sin(a)-50*max(0,-a-.72)
  const edge=r/size
  const vein=sin(14*a+edge*2.5+sin(edge*8)*.2)
  let c=0
  if (edge<1 && edge>.06 && x>r*.23 && a>-.77 && a<1.37) {
    const f=abs(vein)*70+edge*44+rand()*39
    c=edge<.84 ? cool(f*edge+15) : warm(f*.75)
    if (abs(vein)<.1 || (edge>.8 && edge<.855)) c=0
    if (edge>.87 && edge<.96 && cos(a*48)>0) c=127
    if (hypot(x-51,y+27)<13 || hypot(x-38,y-37)<10) c=warm(120-abs(vein)*53)
    if (hypot(x-51,y+27)<7 || hypot(x-38,y-37)<5) c=6
  }
  if (x<4*cos(y/28) || y<0 && y>-51 && abs(x-y*y/100)<.85) c=warm(90+rand()*36)
  return c
}

function bloom(x,y,rand) {
  const r=hypot(x,y), a=atan2(y,x)
  const phi=a+r*.017, b=cos(phi*9)
  const rim=59+24*b
  if (r>rim+4) return 0
  const stripe=sin((r-rim)*1.8)
  const light=exp(-abs(r-rim)*.15)*72+stripe*20+rand()*48
  if (r<12+2*b) return warm(88+rand()*39)
  if (r<35-11*cos((a-r*.04)*9)) return warm(light+40)
  return cool(light+16+b*20)
}

export function artwork(index) {
  const rand=random(0xec401+index)
  const pixels=new Uint8Array(N)
  const draw=[rings,wings,bloom][index]
  for (let i=0;i<N;i++) {
    const x=i%W-W/2+.5, y=Math.floor(i/W)-H/2+.5
    pixels[i]=draw(x,y,rand)
    if (!pixels[i] && rand()<.016) pixels[i]=cool(9+rand()**5*111)
  }
  return pixels
}
