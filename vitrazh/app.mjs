// Inputs are embedded by pack.mjs. Only validated score and pixel data
// can be replaced when a file is opened by the user.
const $=id=>document.getElementById(id)
const unpack=text=>Uint8Array.from(atob(text),ch=>ch.charCodeAt(0))
const moduleOf=text=>new WebAssembly.Module(unpack(text))
const imageModule=moduleOf(IMAGE),audioModule=moduleOf(AUDIO),table=unpack(TABLE)
const tracks=songs.map((song,i)=>({...song,pattern:unpack(SCORES[i])}))
let track=tracks[0]
const canvas=$('canvas'),modal=$('modal'),lines=document.querySelector('.lines')
let editor=glassEditor(imageModule)
const lake=editor.art.data.slice()
let baseline=lake,name='lake',dirty=false,grid=false,ghost=false,redo=false,cinema=false,resume=false
let messageTimer,hideTimer,ticker=null,previous=0,staged=null,brushPoint=null
const sound=soundDeck(audioModule,table,refreshDeck,text=>notice(text,true))
const reduced=matchMedia('(prefers-reduced-motion: reduce)')
const titles=['В такт','0,18 с','0,09 с']
function label(el,text,tip=text) {
  el.title=tip
  el.setAttribute('aria-label',text)
}
function pressed(el,state) {el.setAttribute('aria-pressed',String(state))}
function notice(text,error=false) {
  clearTimeout(messageTimer)
  const el=$(error?'error':'status')
  $('status').hidden=$('error').hidden=true
  el.textContent=text
  el.hidden=false
  messageTimer=setTimeout(()=>{el.hidden=true},error?5000:2700)
}
function hex(rgb) {return '#'+rgb.toString(16).padStart(6,'0').toUpperCase()}
function button(container,kind) {
  const b=document.createElement('button')
  b.className=kind
  $(container).append(b)
  return b
}
function paint(target,indices,previousFrame=null) {
  const ctx=target.getContext('2d',{alpha:false})
  const image=ctx.createImageData(ART_W,ART_H)
  const {colors}=editor.art
  for(let i=0;i<ART_PIXELS;i++) {
    const color=colors[indices[i]]
    const behind=previousFrame?colors[previousFrame[i]]:color
    for(let j=0;j<3;j++) {
      const shift=16-8*j
      const value=(color>>shift)&255
      image.data[4*i+j]=(3*value+((behind>>shift)&255))/4
    }
    image.data[4*i+3]=255
  }
  ctx.putImageData(image,0,0)
}
const frames=Array.from({length:4},(_,i)=>{
  const b=button('frames','frame')
  const preview=document.createElement('canvas'),badge=document.createElement('span')
  preview.width=ART_W
  preview.height=ART_H
  badge.textContent=i+1
  b.append(preview,badge)
  label(b,'Кадр '+(i+1))
  b.onclick=()=>change(()=>editor.frame(i))
  return b
})
const palette=Array.from({length:16},(_,i)=>{
  const b=button('palette','swatch')
  b.onclick=()=>change(()=>editor.color(i))
  return b
})
let previousArt
function refreshCanvas() {
  const {art,tool,pixels}=editor
  paint(canvas,pixels,ghost&&!tool.play?art.frames[(tool.frame+3)%4]:null)
  lines.hidden=tool.play || cinema || !grid
  const showing=tool.play?tool.shown:-1
  frames.forEach((b,i)=>{
    pressed(b,tool.frame===i && !tool.play)
    if (showing===i) b.setAttribute('aria-current','true')
    else b.removeAttribute('aria-current')
  })
}
function refresh() {
  const {art,tool}=editor
  if (previousArt!==art) {
    previousArt=art
    dirty=!art.data.every((v,i)=>baseline[i]===v)
    $('edited').hidden=!dirty
    frames.forEach((b,i)=>paint(b.firstChild,art.frames[i]))
    palette.forEach((b,i)=>{
      const c=art.colors[i],value=hex(c)
      b.style.backgroundColor=value
      b.style.setProperty('--check',((c>>16)*3+((c>>8)&255)*6+(c&255))>1280?'#091021':'#fff')
      label(b,'Цвет '+(i+1)+' · '+value)
    })
  }
  $('filename').textContent=name+'.nxa'
  document.title=(dirty?'• ':'')+name+'.nxa · Витраж'
  $('hex').textContent=hex(art.colors[tool.ink])
  $('hex').style.setProperty('--chip',$('hex').textContent)
  palette.forEach((el,i)=>pressed(el,tool.ink===i))
  pressed($('pick'),tool.pick)
  pressed($('brush'),!tool.pick)
  pressed($('mirror'),tool.mirror)
  pressed($('grid'),grid)
  pressed($('ghost'),ghost)
  $('undo').disabled=!tool.undo
  icon($('undo'),redo?'redo':'undo')
  label($('undo'),redo?'Вернуть действие':'Отменить действие',redo?'Вернуть (Ctrl+Y)':'Отменить (Ctrl+Z)')
  const playText=tool.play?'Остановить показ':'Воспроизвести анимацию'
  for(const id of ['play','film']) {
    icon($(id),tool.play?'pause':'play')
    label($(id),playText,playText+' (пробел)')
  }
  const speed=titles[art.mode]
  icon($('speed'),art.mode?'clock':'music')
  $('speed').querySelector('span').textContent=speed
  label($('speed'),'Сменить скорость, сейчас '+speed,'Сменить скорость (T) · '+speed)
  refreshCanvas()
  cursor()
  wake()
}
function change(action,undo=false) {
  const before=editor.art
  action()
  if (undo) redo=!redo
  else if (editor.art!==before) redo=false
  refresh()
}
function command(key) {
  if (key===keys.undo && !editor.tool.undo) return
  change(()=>{editor.edit();editor.input(key)},key===keys.undo)
}
function animate() {change(()=>editor.input(keys.action,sound.lights))}
$('brush').onclick=()=>change(()=>{editor.edit();if(editor.tool.pick) editor.picker()})
$('pick').onclick=()=>change(()=>editor.picker())
$('mirror').onclick=()=>command(keys.enter)
$('clear').onclick=()=>command(keys.reset)
$('duplicate').onclick=()=>command(keys.duplicate)
$('undo').onclick=()=>command(keys.undo)
$('speed').onclick=()=>{
  change(()=>editor.input(keys.up,sound.lights))
  notice('Показ · '+titles[editor.art.mode])
}
$('play').onclick=$('film').onclick=animate
$('grid').onclick=()=>{grid=!grid;refresh()}
$('ghost').onclick=()=>{ghost=!ghost;refresh()}

// The player drives both the miniature F8 score and the animation's clock.
function chooseTrack() {
  $('tracks').replaceChildren(...tracks.map(song=>new Option(song.title,song.id)))
  $('tracks').value=track.id
  sound.select(track)
}
$('tracks').onchange=()=>{
  track=tracks.find(t=>t.id===$('tracks').value)
  sound.select(track)
}
$('listen').onclick=$('audio').onclick=()=>sound.toggle()
$('volume').oninput=()=>sound.setVolume(Number($('volume').value))
let audible=40
$('mute').onclick=()=>{
  if (sound.volume) {audible=sound.volume;sound.setVolume(0)}
  else sound.setVolume(audible)
}
function refreshDeck() {
  const pending=sound.progress!==null
  const state=pending?'Отменить подготовку':sound.playing?'Пауза в музыке':'Включить музыку'
  $('tempo').textContent=pending?Math.round(sound.progress*100)+'%':track.bpm+' BPM'
  icon($('listen'),pending?'stop':sound.playing?'pause':'play')
  icon($('audio'),sound.playing?'sound':'mute')
  for(const id of ['listen','audio']) label($(id),state,state+' (F9)')
  icon($('mute'),sound.volume?'sound':'mute')
  label($('mute'),sound.volume?'Выключить звук':'Вернуть звук')
  $('volume').value=sound.volume
  $('volume').setAttribute('aria-valuetext',sound.volume+'%')
  notes(true)
  wake()
}
let lastBeat=-1
function notes(force) {
  const beat=Math.floor(sound.frame/Math.floor(720000/track.bpm))%track.pattern.length
  if (!force && beat===lastBeat) return
  lastBeat=beat
  const start=beat&~15
  const ctx=$('notes').getContext('2d')
  ctx.clearRect(0,0,624,176)
  $('notes').setAttribute('aria-label',track.title+', такт '+(start/16+1)+' из '+track.pattern.length/16)
  for(let x=0;x<16;x++) for(let y=0;y<8;y++) {
    const note=(track.pattern[start+x]>>y)&1
    const active=sound.playing && sound.volume && x===(beat&15)
    ctx.fillStyle=active?(note?'#fff5ce':'#875a3f'):note?'#67dec7':x%4===0?'#35485c':'#2b384c'
    ctx.beginPath()
    ctx.roundRect(x*39+2,y*22+2,33,16,4)
    ctx.fill()
  }
}
function wake() {
  if (ticker===null && !document.hidden && (!editor.waiting || sound.playing))
    ticker=requestAnimationFrame(next)
}
function next(now) {
  ticker=null
  if (!editor.waiting && now-previous>=30) {
    previous=now-(now-previous)%30
    editor.input(0,sound.lights)
    refreshCanvas()
  }
  if (sound.playing) notes(false)
  wake()
}
document.addEventListener('visibilitychange',wake)

let heldPointer=null,keyboard=false
function cursor() {
  const hide=!brushPoint || editor.tool.play || cinema
  $('pointer').hidden=$('coords').hidden=hide
  $('mirrorPointer').hidden=hide || !editor.tool.mirror || editor.tool.pick
  if (hide) return
  const {x,y}=brushPoint
  for(const id of ['pointer','mirrorPointer']) {
    $(id).style.left=((id==='pointer'?x:31-x)*100/32)+'%'
    $(id).style.top=(y*100/24)+'%'
  }
  $('coords').textContent=String(x+1).padStart(2,'0')+' · '+String(y+1).padStart(2,'0')
  if (keyboard) $('pointInfo').textContent='Столбец '+(x+1)+', строка '+(y+1)+', цвет '+(editor.pixels[32*y+x]+1)
}
function position(e) {
  const r=canvas.getBoundingClientRect()
  return {x:Math.max(0,Math.min(31,Math.floor((e.clientX-r.left)*32/r.width))),
          y:Math.max(0,Math.min(23,Math.floor((e.clientY-r.top)*24/r.height)))}
}
function movePointer(e,initial=false) {
  if (cinema || (heldPointer!==null && heldPointer!==e.pointerId)) return
  const point=position(e)
  if (!initial && brushPoint?.x===point.x && brushPoint?.y===point.y) return
  brushPoint=point
  keyboard=false
  if (heldPointer===e.pointerId) change(()=>editor.point(point.x,point.y,!initial))
  else cursor()
}
canvas.onpointerdown=e=>{
  if (e.button!==0 || heldPointer!==null) return
  if (cinema || editor.tool.play) {animate();return}
  e.preventDefault()
  canvas.setPointerCapture(e.pointerId)
  heldPointer=e.pointerId
  movePointer(e,true)
}
canvas.onpointermove=e=>movePointer(e)
canvas.onpointerup=e=>{
  if (heldPointer!==e.pointerId) return
  movePointer(e)
  heldPointer=null
  if (e.pointerType!=='mouse') {brushPoint=null;cursor()}
}
canvas.onlostpointercapture=canvas.onpointercancel=e=>{
  if (heldPointer===e.pointerId) {heldPointer=null;brushPoint=null;cursor()}
}
canvas.onpointerleave=()=>{if (heldPointer===null && !keyboard) {brushPoint=null;cursor()}}
canvas.onfocus=()=>{keyboard=true;brushPoint??={x:15,y:11};cursor()}
canvas.onblur=()=>{keyboard=false;brushPoint=null;cursor()}

function reveal() {
  if (!cinema) return
  const controls=$('cinemaControls')
  controls.classList.remove('fade')
  clearTimeout(hideTimer)
  if (!reduced.matches) hideTimer=setTimeout(()=>controls.classList.add('fade'),2500)
}
document.addEventListener('pointermove',reveal)
document.addEventListener('pointerdown',reveal)
function theater(value) {
  cinema=value
  canvas.tabIndex=value?-1:0
  canvas.setAttribute('role',value?'img':'application')
  if (value) canvas.removeAttribute('aria-describedby')
  else canvas.setAttribute('aria-describedby','canvasHelp')
  $('showTitle').hidden=!value
  if (value) {
    resume=editor.tool.play
    document.activeElement?.blur()
    if (!resume) animate()
  } else {
    if (document.fullscreenElement) document.exitFullscreen().catch(()=>{})
    if (editor.tool.play!==resume) animate()
  }
  document.body.classList.toggle('film',value)
  $('cinemaControls').hidden=!value
  if (value) reveal()
  else $('wide').focus({preventScroll:true})
  refresh()
}
$('wide').onclick=()=>theater(true)
$('return').onclick=()=>theater(false)
$('fullscreen').hidden=!document.fullscreenEnabled
$('fullscreen').onclick=()=>{
  const op=document.fullscreenElement?document.exitFullscreen():document.documentElement.requestFullscreen()
  op.catch(()=>notice('Браузер не разрешил полноэкранный режим',true))
}
document.addEventListener('fullscreenchange',()=>label($('fullscreen'),
  document.fullscreenElement?'Выйти из полноэкранного режима':'На весь экран'))

function dialog(id,heading) {
  for(const node of ['start','output','naming','guide','unsaved','compose']) $(node).hidden=node!==id
  $('modalHeading').textContent=heading
  if (!modal.open) modal.showModal()
  else $('close').focus()
  if (id==='naming') {$('title').value=name;$('title').select()}
}
$('help').onclick=()=>dialog('guide','Как рисовать')
$('open').onclick=()=>dialog('start','Открыть')
$('rename').onclick=()=>dialog('naming','Имя рисунка')
$('close').onclick=$('cancel').onclick=()=>modal.close()
modal.onclose=()=>{if (!modal.open) staged=null}
$('naming').onsubmit=e=>{
  e.preventDefault()
  name=$('title').value
  modal.close()
  refresh()
}
function openNow(candidate) {
  ++reading
  editor=glassEditor(imageModule,candidate.data)
  baseline=editor.art.data.slice()
  name=candidate.name
  brushPoint=null
  redo=false
  staged=null
  modal.close()
  refresh()
  $('message').value=candidate.card?.caption??''
  if (candidate.card) {
    if (sound.playing || sound.progress!==null) sound.toggle()
    track={...candidate.card.track,title:name,id:'custom'}
    tracks[3]=track
    chooseTrack()
    $('caption').textContent=candidate.card.caption
    $('caption').hidden=!candidate.card.caption
    document.body.classList.add('receiving')
    $('welcome').hidden=false
    $('status').hidden=$('error').hidden=true
    paint($('postImage'),editor.pixels)
    $('enjoy').focus({preventScroll:true})
    document.title='Для тебя · NEXUS'
  } else notice('Открыт '+name+'.nxa')
}
function offerLoad(data,name,card=null) {
  ++reading
  const next={data,name,card}
  if (dirty) {staged=next;dialog('unsaved','Открыть другой рисунок?')}
  else openNow(next)
}
$('keep').onclick=()=>{save();openNow(staged)}
$('discard').onclick=()=>openNow(staged)
$('blank').onclick=()=>{
  const bytes=editor.art.data.slice()
  bytes.fill(0,ART_DATA)
  bytes[7]=0
  offerLoad(bytes,'glass')
}
$('lake').onclick=()=>offerLoad(lake,'lake')
$('choose').onclick=()=>{modal.close();$('import').click()}
$('import').onchange=()=>{
  const file=$('import').files[0]
  $('import').value=''
  if (file) loadFile(file)
}
function safeStem(filename,fallback) {
  const stem=filename.slice(0,-4).replace(/[^a-z0-9._-]/gi,'_').replace(/^[.]+/,'').slice(0,19)
  return stem && /[a-z0-9]/i.test(stem)?stem:fallback
}
let reading=0
async function loadFile(file) {
  const token=++reading
  try {
    const kind=file.name.toLowerCase().slice(-4)
    if (kind!=='.nxm' && kind!=='.nxa' && kind!=='.nxv') throw Error('Выбери .nxa, .nxm или .nxv')
    if (kind==='.nxa' && file.size!==ART_BYTES) throw Error('Рисунок NXA должен занимать 3144 байта')
    if (kind==='.nxm' && (file.size<42 || file.size>537)) throw Error('Неверный размер партитуры NXM')
    if (kind==='.nxv' && file.size>CARD_MAX) throw Error('Проверь размер открытки NXV')
    const bytes=new Uint8Array(await file.arrayBuffer())
    if (token!==reading) return
    if (kind==='.nxv') {
      const card=readCard(bytes)
      offerLoad(card.art,safeStem(file.name,'card'),card)
    } else if (kind==='.nxa') {
      offerLoad(readArt(bytes).data,safeStem(file.name,'glass'))
    } else {
      const song=readScore(bytes)
      track={...song,id:'custom',title:safeStem(file.name,'music')}
      tracks[3]=track
      chooseTrack()
      notice('Партитура открыта · '+track.title)
    }
  } catch (error) {notice(error.message,true)}
}
document.addEventListener('dragover',e=>{
  if (!e.dataTransfer.types.includes('Files')) return
  e.preventDefault()
  if (!modal.open && !cinema && $('welcome').hidden) $('drop').hidden=false
})
document.addEventListener('dragleave',e=>{if (!e.relatedTarget) $('drop').hidden=true})
document.addEventListener('drop',e=>{
  e.preventDefault()
  $('drop').hidden=true
  if (modal.open || cinema || !$('welcome').hidden) return
  if (e.dataTransfer.files.length===1) loadFile(e.dataTransfer.files[0])
  else notice('Открывай по одному файлу',true)
})
window.addEventListener('beforeunload',event=>{
  if (dirty) {event.preventDefault();event.returnValue=true}
})

function download(filename,data,type) {
  const blob=data instanceof Blob?data:new Blob([data],{type})
  const url=URL.createObjectURL(blob)
  const a=document.createElement('a')
  a.href=url
  a.download=filename
  a.click()
  setTimeout(()=>URL.revokeObjectURL(url),20000)
  notice('В загрузки · '+filename)
}
function save() {
  download(name+'.nxa',editor.art.data,'application/octet-stream')
  baseline=editor.art.data.slice()
  dirty=false
  $('edited').hidden=true
  refresh()
}
$('save').onclick=save
$('exports').onclick=()=>dialog('output','Экспорт')
$('letter').onclick=()=>{
  $('composeError').hidden=true
  $('enclosed').textContent=name+'.nxa · '+track.title+' · '+track.bpm+' BPM'
  dialog('compose','Музыкальная открытка')
  $('message').focus()
}
$('compose').onsubmit=e=>{
  e.preventDefault()
  try {
    const raw=writeCard(editor.art.data,track,$('message').value)
    if (e.submitter===$('page')) {
      const html=letterPage(template,vitrazh,btoa(String.fromCharCode(...raw)))
      download(name+'.html',html,'text/html;charset=utf-8')
    } else download(name+'.nxv',raw,'application/octet-stream')
    modal.close()
  } catch (error) {
    $('composeError').hidden=false
    $('composeError').textContent=error.message
  }
}
function receive(play,listen) {
  $('welcome').hidden=true
  document.body.classList.remove('receiving')
  if (listen) sound.toggle()
  if (play) theater(true)
  else {
    refresh()
    $('rename').focus({preventScroll:true})
  }
}
$('enjoy').onclick=()=>receive(true,true)
$('silent').onclick=()=>receive(true,false)
$('edit').onclick=()=>receive(false,false)
$('gif').onclick=()=>{
  modal.close()
  download(name+'.gif',animationGif(editor.art.data,track.bpm),'image/gif')
}
$('png').onclick=()=>{
  modal.close()
  const src=document.createElement('canvas'),out=document.createElement('canvas')
  src.width=ART_W
  src.height=ART_H
  paint(src,editor.pixels)
  out.width=640
  out.height=480
  const ctx=out.getContext('2d')
  ctx.imageSmoothingEnabled=false
  ctx.drawImage(src,0,0,out.width,out.height)
  const filename=name+'.png'
  out.toBlob(data=>{
    if (data) download(filename,data)
    else notice('Не удалось записать PNG. Попробуй ещё раз.',true)
  })
}
function songName() {return track.id==='custom'?track.title:track.id}
$('nxm').onclick=()=>{
  modal.close()
  download(songName()+'.nxm',writeScore(track),'application/octet-stream')
}
$('wav').onclick=()=>{
  modal.close()
  download(songName()+'.wav',waveFile(audioModule,table,[track]),'audio/wav')
}

const directions={ArrowLeft:[-1,0],ArrowRight:[1,0],ArrowUp:[0,-1],ArrowDown:[0,1]}
const commands={KeyK:'brush',KeyM:'mirror',KeyI:'pick',KeyG:'grid',KeyO:'ghost',
  KeyR:'clear',KeyT:'speed',KeyB:'wide',F9:'listen',Slash:'help'}
const shortcuts={KeyO:'open',KeyS:'save',KeyD:'duplicate',KeyZ:'undo',KeyY:'undo'}
document.addEventListener('keydown',e=>{
  if (modal.open || e.altKey || e.defaultPrevented) return
  if (!$('welcome').hidden) {
    if (e.code==='Escape') receive(false,false)
    return
  }
  const key=e.code,modifier=e.ctrlKey || e.metaKey
  function act(fn,repeat=false) {
    e.preventDefault()
    if (!e.repeat || repeat) fn()
  }
  if (cinema) {
    reveal()
    if (key==='Escape' || key==='KeyB') act(()=>theater(false))
    else if (key==='F9') act(()=>sound.toggle())
    else if (key==='Space' && !e.target.matches('button:focus-visible')) act(animate)
    return
  }
  if (modifier) {
    if (shortcuts[key]) act(()=>$(shortcuts[key]).click())
    return
  }
  if (e.target.matches('input,select')) return
  if (key==='Space' && !e.target.matches('button:focus-visible')) {act(animate);return}
  if (e.target===canvas && directions[key]) {
    act(()=>{
      if (editor.tool.play) animate()
      const [dx,dy]=directions[key],{x,y}=brushPoint??{x:15,y:11}
      keyboard=true
      brushPoint={x:Math.min(31,Math.max(0,x+dx)),y:Math.min(23,Math.max(0,y+dy))}
      if (e.shiftKey) change(()=>editor.point(brushPoint.x,brushPoint.y))
      cursor()
    },true)
  } else if (e.target===canvas && key==='Enter') {
    act(()=>{const {x,y}=brushPoint??{x:15,y:11};change(()=>editor.point(x,y))})
  } else if (key==='ArrowLeft' || key==='ArrowRight') act(()=>command(key==='ArrowLeft'?keys.left:keys.right),true)
  else if (/^Digit[1-8]$/.test(key)) act(()=>change(()=>editor.color(2*(Number(key.slice(-1))-1))))
  else if (commands[key]) act(()=>$(commands[key]).click())
})
chooseTrack()
refresh()
if (packet) {
  try {
    const card=readCard(unpack(packet))
    openNow({data:card.art,name:'card',card})
  } catch {notice('Повреждённая открытка. Открыт исходный рисунок.',true)}
}
