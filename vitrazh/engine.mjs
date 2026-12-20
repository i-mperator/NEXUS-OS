import {liveInstance,keys,WIDTH} from '../build/sdk/core/surface.mjs'
import {readArt,ART_BYTES,ART_PIXELS,ART_W,ART_H} from '../build/sdk/core/animation.mjs'

// The UI sends the same native key bits and logical coordinates as
// stage.c. All drawing, interpolation, tools, animation and document
// writes belong to the compiled NEX editor.
export function glassEditor(module,bytes) {
  const app=liveInstance(module,true)
  if (bytes) app.state.set(readArt(bytes).data)
  const draw=new Uint8Array(ART_PIXELS)
  let art,tool
  function input(events=0,music=0) {
    const screen=app.next(events,0,music)
    if (!screen) throw Error('Витраж завершил работу')
    // Tool immediately follows the 3144-byte NXA1 region in the state page.
    const [frame,ink,pick,mirror,play,prev]=app.state.subarray(ART_BYTES,ART_BYTES+6)
    const file=app.document
    if (!art || !file.every((v,i)=>v===art.data[i])) art=readArt(file)
    const size=play?4:3,start=play?16:0
    for (let y=0;y<ART_H;y++) for(let x=0;x<ART_W;x++)
      draw[y*ART_W+x]=screen[y*size*WIDTH+start+x*size]
    tool={frame,ink,pick:!!pick,mirror:!!mirror,play:!!play,undo:prev<4,shown:app.state[ART_BYTES+9]}
  }
  function click(x,y,drag=false) {
    input(keys.mouse|(drag?keys.drag:0)|(x<<8)|(y<<16))
  }
  function edit() {if (tool.play) input(keys.action)}
  function point(x,y,drag=false) {
    if (!Number.isInteger(x) || !Number.isInteger(y) || x<0 || x>=ART_W || y<0 || y>=ART_H) return
    edit()
    click(3*x+1,3*y+1,drag)
  }
  input()
  return {
    input,edit,point,
    get art(){return art},
    get tool(){return tool},
    get pixels(){return draw},
    get waiting(){return app.waiting},
    color(i) {edit();click(107+(i%4)*14,8+Math.floor(i/4)*10)},
    frame(i) {edit();click(16+32*i,80)},
    picker() {edit();click(108,50)}
  }
}
