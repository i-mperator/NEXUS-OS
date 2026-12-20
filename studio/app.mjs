const shapes={
  mail:'M2 5h20v14H2zM2 5l10 8L22 5',
  info:'M12 11v6 M12 7v.3 M22 12a10 10 0 1 1-20 0 10 10 0 0 1 20 0',
  mute:'M11 4 5 9H2v6h3l6 5z M16 9l6 6m0-6-6 6',
  sound:'M11 4 5 9H2v6h3l6 5z M15 8q4 4 0 8 M18 5q7 7 0 14',
  download:'M4 15v5h16v-5M12 3v12m-5-5 5 5 5-5',
  upload:'M4 15v5h16v-5M12 15V3m-5 5 5-5 5 5',
  camera:'M3 7h4l2-3h6l2 3h4v13H3z M16 13a4 4 0 1 1-8 0 4 4 0 1 1 8 0',
  expand:'M3 9V3h6m6 0h6v6m0 6v6h-6m-6 0H3v-6',
  shrink:'M9 3v6H3m12-6v6h6M3 15h6v6m6 0v-6h6',
  target:'M12 2v5m0 10v5M2 12h5m10 0h5M20 12a8 8 0 1 1-16 0 8 8 0 1 1 16 0',
  play:'M5 3v18l15-9z',pause:'M6 4h3v16H6zM15 4h3v16h-3z',
  prev:'M5 5v14m14-14L9 12l10 7z',next:'M19 5v14M5 5l10 7-10 7z',
  reverse:'M4 10a8.3 8.3 0 1 1 1.7 8M3 4v7h7',
  pen:'M4 16 17 3l4 4L8 20l-5 1z M14 6l4 4',
  wave:'M1 9q3-6 7 0t7 0 8 0M1 15q3-6 7 0t7 0 8 0',
  shift:'M2 6h13l-3-3m10 9H4l3-3m-5 9h15l-3 3',
  vortex:'M20 6c-6-7-17-2-17 6s10 12 16 6c5-5 0-13-6-12-7 1-7 10-1 10 4 0 5-5 1-5',
  code:'M7 6l-6 6 6 6m10 0 6-6-6-6M14 3l-4 18',
  check:'M8 12l3 3 6-6M22 12a10 10 0 1 1-20 0 10 10 0 0 1 20 0',
  close:'M5 5l14 14m0-14L5 19'
}
const $=id=>document.getElementById(id)
function icon(name) {
  const fill=['play','pause'].includes(name)?'currentColor':'none'
  return `<svg viewBox="0 0 24 24" fill="${fill}" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="${shapes[name]}"/></svg>`
}
document.querySelectorAll('[data-icon]').forEach(el=>el.insertAdjacentHTML('afterbegin',icon(el.dataset.icon)))
const unpack=str=>Uint8Array.from(atob(str),ch=>ch.charCodeAt(0))
const binary=unpack(BINARY)
const presets=[0,1,2].map(artwork)
const hex=value=>value.toString(16).toUpperCase().padStart(8,'0')
const pad=n=>String(n).padStart(3,'0')
const number=n=>n.toLocaleString('ru-RU')
let vm, target, capsule, preset, path, verified, original, imported
let direction=0, rate=1, animation, audio, lastNote=0, messageTimer
const reduced=matchMedia('(prefers-reduced-motion: reduce)').matches

function notify(text) {
  clearTimeout(messageTimer)
  $('toast').textContent=text
  $('toast').hidden=false
  messageTimer=setTimeout(()=>$('toast').hidden=true,3500)
}

// Draw 61,440 samples into one small bitmap. A fixed subpixel mask and a
// blurred duplicate give the enlarged image its luminous phosphor appearance.
const bitmap=document.createElement('canvas')
bitmap.width=W; bitmap.height=H
const ink=bitmap.getContext('2d')
const rgba=ink.createImageData(W,H)
const packed=new Uint32Array(rgba.data.buffer)
const colors=new Uint32Array(new Uint8Array(palette.flatMap(rgb=>[...rgb,255])).buffer)
function paint(field,canvas) {
  const ctx=canvas.getContext('2d')
  for (let i=0;i<N;i++) packed[i]=colors[field[i]]
  ink.putImageData(rgba,0,0)
  if (canvas.width===W) {ctx.drawImage(bitmap,0,0);return}
  ctx.save()
  ctx.imageSmoothingEnabled=false
  ctx.drawImage(bitmap,0,0,canvas.width,canvas.height)
  ctx.globalCompositeOperation='screen'
  ctx.imageSmoothingEnabled=true
  ctx.globalAlpha=.4
  ctx.filter='blur(12px)'
  ctx.drawImage(bitmap,0,0,canvas.width,canvas.height)
  ctx.restore()
  if (canvas.clientWidth<760) return
  ctx.fillStyle=mask
  ctx.fillRect(0,0,canvas.width,canvas.height)
}
const dot=document.createElement('canvas')
dot.width=dot.height=4
const stipple=dot.getContext('2d')
stipple.fillStyle='rgba(0,3,10,.5)'
stipple.fillRect(0,0,4,4)
stipple.clearRect(0,0,3,3)
const mask=$('screen').getContext('2d').createPattern(dot,'repeat')
function drawPath() {
  const ctx=$('trail').getContext('2d')
  ctx.clearRect(0,0,W*4,H*4)
  if (!path) return
  ctx.lineWidth=3
  ctx.shadowColor='#030610'
  ctx.shadowBlur=6
  path.forEach(([x,y],i)=>{
    if (!i) return
    const [a,b]=path[i-1]
    ctx.strokeStyle=i<=vm.t?'#ffb465':'#d7f0ff95'
    if (Math.abs(x-a)<W/2 && Math.abs(y-b)<H/2) {
      ctx.beginPath()
      ctx.moveTo(a*4+2,b*4+2)
      ctx.lineTo(x*4+2,y*4+2)
      ctx.stroke()
    }
  })
  const [x,y]=path[vm.t]
  ctx.strokeStyle='white'
  ctx.beginPath()
  ctx.arc(x*4+2,y*4+2,13,0,Math.PI*2)
  ctx.stroke()
  $('coordinates').textContent=path[0].join(',')+' → '+path.at(-1).join(',')
}
function traceParticle(x,y) {
  path=x==null?null:vm.trace(x,y,vm.t)
  $('track').setAttribute('aria-pressed',!!path)
  $('track').innerHTML=icon(path?'close':'target')+(path?'Скрыть путь':'Путь частицы')
  $('coordinates').textContent='320 × 192'
  drawPath()
}
function render() {
  paint(vm.field,$('screen'))
  drawPath()
  $('seek').value=vm.t
  $('ruler').style.setProperty('--progress',vm.t/vm.horizon*100+'%')
  $('tick').textContent=pad(vm.t)
  $('phase').textContent=vm.t===vm.horizon?'ФОКУС':vm.t===0?'ЗЕРНО':vm.t===vm.stamp?'ПИСЬМО':direction===1?'ВПЕРЁД':direction===-1?'НАЗАД':'ПАУЗА'
  $('prev').disabled=vm.t===0
  $('next').disabled=vm.t===vm.horizon
  if (vm.t===vm.horizon) {
    verified=0
    for (let i=0;i<N;i++) if (target[i]===vm.field[i]) verified++
    $('match').classList.toggle('bad',verified!==N)
    $('match').innerHTML=verified===N ? icon('check')+(imported?'Сумма подтверждена':'Точное совпадение') : icon('close')+'Есть расхождения'
    $('cells').textContent=imported?'—':number(verified)+' / '+number(N)
  }
}
function horizonText(n) {
  const word=n%10===1 && n%100!==11?'такт':n%10>=2 && n%10<=4 && !(n%100>=12 && n%100<=14)?'такта':'тактов'
  $('length').value=n+' '+word
  $('duration').style.setProperty('--progress',(n-1)/239*100+'%')
}
function install(pixels,end,law,index,bytes,mark=0) {
  stop()
  const fresh=engine(binary)
  const data=bytes??fresh.encode(pixels,end,law,mark)
  const goal=bytes?fresh.decode(bytes):pixels
  fresh.seek(fresh.horizon)
  imported=!!bytes
  original=null
  vm=fresh
  $('marker').hidden=!vm.stamp
  $('ruler').style.setProperty('--stamp',vm.stamp/vm.horizon*100+'%')
  $('letter').classList.toggle('active',!!vm.stamp)
  $('letter').disabled=vm.horizon<2
  capsule=data
  target=goal
  preset=index
  $('end').textContent=pad(vm.horizon)
  $('seek').max=vm.horizon
  $('duration').value=vm.horizon
  horizonText(vm.horizon)
  $('labels').replaceChildren()
  const divisions=Math.min(5,vm.horizon)
  for (let i=0;i<=divisions;i++) {
    const label=document.createElement('span')
    label.textContent=pad(Math.round(i*vm.horizon/divisions))
    $('labels').append(label)
  }
  $('seed').textContent=hex(new DataView(data.buffer,data.byteOffset).getUint32(16,true))
  $('goal').textContent=hex(vm.sum())
  for (const [id,current] of [['laws',vm.law],['presets',preset]]) {
    Array.from($(id).children).forEach((btn,i)=>btn.setAttribute('aria-pressed',current===i))
  }
  traceParticle()
  render()
}
function note(freq,delay=0,duration=.24) {
  if (!audio || audio.state!=='running') return
  const osc=audio.createOscillator(), gain=audio.createGain()
  const start=audio.currentTime+delay
  osc.frequency.value=freq
  gain.gain.setValueAtTime(.0001,start)
  gain.gain.exponentialRampToValueAtTime(.055,start+.02)
  gain.gain.exponentialRampToValueAtTime(.0001,start+duration)
  osc.connect(gain).connect(audio.destination)
  osc.start(start); osc.stop(start+duration+.01)
}
$('sound').onclick=async()=>{
  if (!audio) audio=new AudioContext()
  if ($('sound').getAttribute('aria-pressed')==='false') {
    await audio.resume()
    note(330); note(495,.09)
  } else await audio.suspend()
  const on=audio.state==='running'
  $('sound').innerHTML=icon(on?'sound':'mute')
  $('sound').setAttribute('aria-pressed',on)
  $('sound').setAttribute('aria-label',on?'Выключить звук':'Включить звук')
}
function stop() {
  direction=0
  cancelAnimationFrame(animation)
  $('play').innerHTML=icon('play')+'<span>Запуск</span>'
  $('reverse').setAttribute('aria-pressed',false)
}
function jump(t) {
  stop()
  vm.seek(Math.max(0,Math.min(vm.horizon,t)))
  render()
}
function play(sign) {
  if (direction===sign) return jump(vm.t)
  stop()
  direction=sign
  if (direction===1 && vm.t===vm.horizon) vm.seek(0)
  if (direction===-1 && vm.t===0) vm.seek(vm.horizon)
  $('play').innerHTML=icon('pause')+'<span>Пауза</span>'
  $('reverse').setAttribute('aria-pressed',sign<0)
  render()
  let last=performance.now(),carry=0,holdUntil=0
  function frame(now) {
    if (now<holdUntil) {
      last=now
      animation=requestAnimationFrame(frame)
      return
    }
    carry+=Math.min(150,now-last)*rate*(reduced ? .015 : .030)
    last=now
    const ticks=Math.floor(carry)
    if (ticks) {
      carry-=ticks
      const dest=Math.max(0,Math.min(vm.horizon,vm.t+direction*ticks))
      if (vm.stamp && (vm.stamp-vm.t)*direction>0 && (dest-vm.stamp)*direction>=0) {
        vm.seek(vm.stamp)
        holdUntil=now+1400
        note(392,0,1.2); note(587,.12,1.2)
      } else vm.seek(dest)
      if (vm.t===vm.horizon || vm.t===0) {
        stop()
        ;[220,330,440,554.37,659.25].forEach((freq,i)=>note(freq,(vm.t?i:4-i)*.08,1.3))
      } else if (now-lastNote>145) {
        const sample=vm.field[vm.t*197%N]
        note([110,165,220,246.94,329.63,369.99,440][sample%7],0,.55)
        lastNote=now
      }
      render()
    }
    if (direction) animation=requestAnimationFrame(frame)
  }
  animation=requestAnimationFrame(frame)
}
$('play').onclick=()=>direction?jump(vm.t):play(1)
$('reverse').onclick=()=>play(-1)
$('prev').onclick=()=>jump(vm.t-1)
$('next').onclick=()=>jump(vm.t+1)
$('speed').onclick=()=>{
  rate=rate===1?2:rate===2 ? .5 : 1
  $('speed').textContent=rate+'×'
}
$('seek').oninput=e=>jump(+e.target.value)
$('duration').oninput=e=>horizonText(+e.target.value)
$('duration').onchange=e=>install(original?.pixels??target,+e.target.value,vm.law,original?.index??preset)
Array.from($('presets').children).forEach((btn,i)=>{
  paint(presets[i],btn.querySelector('canvas'))
  btn.onclick=()=>install(presets[i],vm.horizon,vm.law,i)
})
Array.from($('laws').children).forEach((btn,i)=>btn.onclick=()=>install(original?.pixels??target,vm.horizon,i,original?.index??preset))
$('trail').onclick=e=>{
  const box=e.currentTarget.getBoundingClientRect()
  traceParticle(Math.min(W-1,Math.floor(e.offsetX/box.width*W)),Math.min(H-1,Math.floor(e.offsetY/box.height*H)))
}
$('track').onclick=()=>path?traceParticle():traceParticle(160,94)
$('expand').onclick=()=>{
  const expanded=document.body.classList.toggle('expanded')
  $('expand').innerHTML=icon(expanded?'shrink':'expand')
  $('expand').title=expanded?'Свернуть поле (F)':'Развернуть поле (F)'
  $('expand').setAttribute('aria-label',$('expand').title)
}
document.addEventListener('keydown',e=>{
  if ($('dialog').open || e.ctrlKey || e.metaKey || e.altKey) return
  if (e.target===$('trail')) {
    if (['KeyW','KeyA','KeyS','KeyD','Enter','Space'].includes(e.code)) {
      e.preventDefault()
      const [x,y]=path?.[vm.t]??[160,94]
      traceParticle((x+(e.code==='KeyD')-(e.code==='KeyA')+W)%W,(y+(e.code==='KeyS')-(e.code==='KeyW')+H)%H)
      return
    }
  }
  if (e.target.tagName==='INPUT' || e.code==='Space' && e.target.tagName==='BUTTON') return
  switch(e.code) {
    case 'Space': e.preventDefault(); $('play').click(); break
    case 'ArrowLeft': e.preventDefault(); $('prev').click(); break
    case 'ArrowRight': e.preventDefault(); $('next').click(); break
    case 'KeyR': $('reverse').click(); break
    case 'KeyF': $('expand').click(); break
    case 'Escape':
      if (document.body.classList.contains('expanded')) $('expand').click()
      else traceParticle()
      break
  }
})
function modal(title,html,wide=false) {
  jump(vm.t)
  $('dialog').classList.toggle('wide',wide)
  $('heading').textContent=title
  $('body').innerHTML=html
  $('dialog').showModal()
}
$('close').onclick=()=>$('dialog').close()
function save(blob,filename) {
  const link=document.createElement('a')
  link.download=filename
  link.href=URL.createObjectURL(blob instanceof Blob ? blob : new Blob([blob]))
  link.click()
  setTimeout(()=>URL.revokeObjectURL(link.href),30000)
}
$('photo').onclick=()=>{
  const tick=vm.t
  $('screen').toBlob(blob=>save(blob,'echo-'+tick+'.png'))
}
$('export').onclick=()=>{
  modal('Забрать эксперимент',`
    <p>Оба файла содержат зерно и параметры опыта. Финальный кадр собирается заново при каждом запуске.</p>
    <button class="file" id="asDisk">Загрузочный диск · .img<small>1 МиБ · для QEMU x86-64 с BIOS</small></button>
    <pre>qemu-system-x86_64 -m 32M -nic none -drive file=nexus.img,format=raw,snapshot=on -serial stdio</pre>
    <p>В эмуляторе нажми R для возврата, F для движения вперёд. Пробел ставит на паузу. Стрелки меняют такт.</p>
    <button class="file" id="asData">Капсула · .echo<small>61 464 байта · открыть здесь через «Открыть»</small></button>`)
  $('asDisk').onclick=()=>save(bootImage(unpack(BASE),capsule),'nexus.img')
  $('asData').onclick=()=>save(capsule,'nexus.echo')
}
function viewCode(){
  modal('echo.nex',`<p>Именно этот исходник NEXC собирает для WebAssembly и для ядра x86-64.</p><div class="tools"><button id="backToStudio">← Студия</button><button id="source">Скачать .nex</button></div><pre id="program"></pre>`,true)
  $('backToStudio').onclick=openStudio
  $('program').textContent=SOURCE
  $('source').onclick=()=>save(SOURCE,'echo.nex')
}
$('info').onclick=()=>modal('Что, если написать будущее?',`
  <p>Ты задаёшь последний кадр. ECHO вычисляет, где должна начинаться каждая частица, чтобы все они вовремя оказались на своих местах.</p>
  <p><strong>01 · Нажми «Запуск».</strong> За основу берётся пёстрое зерно. На каждом такте программа сдвигает строки и столбцы по кольцу. Цвет каждой ячейки сохраняется.</p>
  <p><strong>02 · Выбери точку на поле.</strong> Оранжевая линия показывает пройденный путь, светлая — оставшийся. На краях поля путь продолжается с противоположной стороны.</p>
  <p><strong>03 · Нарисуй свой финал.</strong> Можно открыть PNG, JPEG, WebP или капсулу ECHO. Файлы обрабатываются локально. При смене цели или закона зерно вычисляется заново.</p>
  <p><strong>04 · Нажми на конверт.</strong> Впиши послание в промежуточный такт. Смена закона или горизонта снимает метку и возвращает исходную цель. Для загруженной капсулы исходной целью служит её финал.</p>
  <p><strong>05 · Проверь результат.</strong> Панель показывает последний полный прогон и контрольные суммы FNV-1a. При открытии капсулы эталон восстанавливается из неё и проверяется по сумме. Экспорт диска запускает ту же программу на виртуальном процессоре.</p>
  <p>Модель обратима по построению. Это способ задать вход вычисления через его выход. Он не предсказывает реальные события и не сжимает данные.</p>`)
function quantize(canvas) {
  const bytes=canvas.getContext('2d').getImageData(0,0,W,H).data
  const pixels=new Uint8Array(N), cache=new Map()
  for (let i=0;i<N;i++) {
    const j=i*4, r=bytes[j],g=bytes[j+1],b=bytes[j+2]
    if (!bytes[j+3]) continue
    const key=(r<<16)+(g<<8)+b
    let best=cache.get(key)
    if (best===undefined) {
      let min=Infinity
      for (let k=0;k<256;k++) {
        const [u,v,w]=palette[k], distance=(u-r)**2+(v-g)**2+(w-b)**2
        if (distance<min) {best=k;min=distance}
      }
      cache.set(key,best)
    }
    pixels[i]=best
  }
  return pixels
}
$('upload').onclick=()=>$('file').click()
$('file').onchange=async e=>{
  const file=e.target.files[0]
  if (!file) return
  e.target.value=''
  jump(vm.t)
  try {
    if (file.size>12*1024*1024) throw Error('Выбери файл до 12 МиБ')
    if (/\.echo$/i.test(file.name)) {
      install(null,null,null,-1,new Uint8Array(await file.arrayBuffer()))
    } else {
      if (!/\.(jpe?g|png|webp)$/i.test(file.name)) throw Error('Поддерживаются PNG, JPEG, WebP и ECHO')
      const img=await createImageBitmap(file)
      const scale=Math.min(W/img.width,H/img.height)
      const canvas=document.createElement('canvas')
      canvas.width=W;canvas.height=H
      const ctx=canvas.getContext('2d')
      ctx.fillStyle='#070a10';ctx.fillRect(0,0,W,H)
      ctx.drawImage(img,(W-img.width*scale)/2,(H-img.height*scale)/2,img.width*scale,img.height*scale)
      img.close()
      install(quantize(canvas),vm.horizon,vm.law,-1)
    }
    notify('Кадр загружен')
  } catch(error) {
    notify(error instanceof DOMException?'Не удалось прочитать изображение':error.message)
  }
}
$('draw').onclick=()=>{
  modal('Нарисуй будущий кадр',`
    <canvas id="editor" width="320" height="192" aria-label="Рисование указателем"></canvas>
    <div class="tools" id="brush">
      <button aria-pressed="true">Янтарь</button><button>Лёд</button><button>Ластик</button>
      <button id="undo">Отменить</button><button id="clear">Очистить</button>
    </div>
    <div class="tools"><input type="text" maxlength="24" id="text" aria-label="Текст" placeholder="Твой текст"><button id="print">Вписать</button></div>
    <div class="tools"><span id="hint">Нарисуй линию или добавь текст.</span><button class="primary" id="apply">Применить</button></div>`,true)
  const canvas=$('editor'), ctx=canvas.getContext('2d',{willReadFrequently:true})
  const history=[], colors=['#ffc86d','#a9dcff','#070a10']
  let brush=0, previous
  const clear=()=>{ctx.fillStyle=colors[2];ctx.fillRect(0,0,W,H)}
  function remember() {
    history.push(ctx.getImageData(0,0,W,H))
    if (history.length>32) history.shift()
    $('undo').disabled=false
  }
  function mark() {
    const empty=!quantize(canvas).some(Boolean)
    $('hint').textContent=empty?'Нарисуй линию или добавь текст.':'320 × 192'
    $('apply').disabled=empty
  }
  clear()
  $('undo').disabled=true
  mark()
  for (let i=0;i<3;i++) $('brush').children[i].onclick=()=>{
    brush=i
    for (let k=0;k<3;k++) $('brush').children[k].setAttribute('aria-pressed',k===i)
  }
  $('clear').onclick=()=>{remember();clear();mark()}
  $('undo').onclick=()=>{
    ctx.putImageData(history.pop(),0,0)
    $('undo').disabled=!history.length
    mark()
  }
  $('print').onclick=()=>{
    const text=$('text').value.trim()
    if (!text) { $('text').focus();return }
    remember()
    ctx.textAlign='center';ctx.textBaseline='middle'
    ctx.font='bold 76px Arial,sans-serif'
    ctx.fillStyle=colors[brush]
    ctx.fillText(text,160,99,300)
    mark()
  }
  $('text').onkeydown=e=>{if(e.key==='Enter') $('print').click()}
  function stroke(e) {
    const box=canvas.getBoundingClientRect()
    const point=[e.offsetX*W/box.width,e.offsetY*H/box.height]
    ctx.beginPath()
    ctx.lineWidth=brush===2?11:3
    ctx.lineCap='round'
    ctx.strokeStyle=colors[brush]
    if (previous) {
      ctx.moveTo(...previous)
      ctx.lineTo(...point)
      ctx.stroke()
    } else {
      ctx.fillStyle=colors[brush]
      ctx.arc(...point,ctx.lineWidth/2,0,Math.PI*2)
      ctx.fill()
    }
    previous=point
  }
  canvas.onpointerdown=e=>{
    canvas.setPointerCapture(e.pointerId)
    remember()
    previous=null
    stroke(e)
  }
  canvas.onpointermove=e=>{if (canvas.hasPointerCapture(e.pointerId)) stroke(e)}
  canvas.onpointerup=mark
  canvas.onpointercancel=mark
  $('apply').onclick=()=>{
    install(quantize(canvas),vm.horizon,vm.law,-1)
    $('dialog').close()
    if (!reduced) play(1)
  }
}
install(presets[0],120,0,0)
new ResizeObserver(()=>paint(vm.field,$('screen'))).observe($('screen'))

$('letter').onclick=()=>{
  const base=original??{pixels:target,index:preset}
  const tick=vm.stamp||Math.floor(vm.horizon/2)
  modal('Письмо во времени',`
    <p>Оставь сообщение на такте <strong>${tick}</strong>. Оно появится на пути к финалу даже при загрузке диска в QEMU.</p>
    <canvas id="preview" width="320" height="192" aria-label="Предпросмотр послания"></canvas>
    <div class="tools"><input type="text" id="letterText" value="ПРИВЕТ" aria-label="Послание" maxlength="16"><button id="look">Показать финал</button></div>
    <p id="estimate"></p>
    <p>Письмо меняет будущий кадр. Каждая буква занимает частицы, которые иначе оказались бы в других цветах. Сохраним все остальные точки.</p>
    <div class="tools"><button id="without">Убрать письмо</button><button class="primary" id="apply">Вписать и запустить</button></div>`)
  $('without').hidden=!original
  $('without').style.display=original?'inline-flex':'none'
  $('without').onclick=()=>{
    install(base.pixels,vm.horizon,vm.law,base.index)
    $('dialog').close()
  }
  const canvas=$('preview'), ctx=canvas.getContext('2d',{willReadFrequently:true})
  const test=engine(binary)
  let plan, showFinal=false, mid
  function update() {
    const text=$('letterText').value.trim()
    ctx.clearRect(0,0,W,H)
    ctx.textAlign='center'
    ctx.textBaseline='middle'
    ctx.font='900 57px Arial,sans-serif'
    ctx.fillStyle='white'
    ctx.fillText(text,160,99,284)
    const alpha=ctx.getImageData(0,0,W,H).data
    const clauses=[]
    for (let i=0;i<N;i++) if (alpha[i*4+3]>100) clauses.push({index:i,tick,value:127})
    plan=solve(binary,base.pixels,vm.horizon,vm.law,clauses)
    $('apply').disabled=!clauses.length
    $('estimate').textContent=clauses.length?
      'Минимум изменений в финале — '+number(plan.cost)+' из '+number(N)+' ('+(100*plan.cost/N).toFixed(2)+' %).':'Введи текст послания.'
    test.encode(plan.result,vm.horizon,vm.law)
    mid=test.seek(tick)
    paint(showFinal?plan.result:mid,canvas)
  }
  $('look').onclick=()=>{
    showFinal=!showFinal
    $('look').textContent=showFinal?'Показать письмо':'Показать финал'
    paint(showFinal?plan.result:mid,canvas)
  }
  $('letterText').oninput=update
  $('apply').onclick=()=>{
    install(plan.result,vm.horizon,vm.law,-1,null,tick)
    original=base
    $('dialog').close()
    if (reduced) jump(tick)
    else play(1)
  }
  update()
}

$('signal').onclick=()=>{
  const plan=compose(binary,SCORE)
  if (!plan.ok) return notify('Сценарий противоречив')
  install(plan.result,SCORE.horizon,SCORE.law,-1,null,SCORE.stamp)
  original={pixels:presets[SCORE.art],index:SCORE.art}
  if (reduced) jump(SCORE.stamp)
  else play(1)
}

let draft=LENS
function openStudio() {
  modal('Студия NEX',`
    <p>Напиши функцию цвета для координат x и y. Младший байт результата выбирает один из 256 оттенков. Сборка выполняется здесь, без сервера.</p>
    <div class="ide">
      <textarea id="draft" aria-label="Программа NEX" rows="17" spellcheck="false" maxlength="6000" autocapitalize="off" autocomplete="off"></textarea>
      <div>
        <canvas id="result" width="320" height="192" aria-label="Результат программы"></canvas>
        <canvas id="gradient" width="256" height="1" aria-label="Палитра от 0 до 255"></canvas>
        <div class="mono legend"><span>0</span><span>127 / 128</span><span>255</span></div>
        <div id="diagnostic" role="status"></div>
        <div class="tools">
          <button id="reset">Пример</button>
          <button id="compile">Собрать</button>
        </div>
      </div>
    </div>
    <div class="tools studioActions">
      <button id="viewCode">echo.nex</button>
      <button id="asSource">↓ .nex</button>
      <button id="asWasm">↓ WASM</button>
      <button id="asElf">↓ ELF</button>
      <button class="primary" id="apply">В эксперимент</button>
    </div>
    <details><summary>Как запустить ELF и что поддерживает генератор</summary>
      <p>Для собственных программ под Linux x86-64. Сборка ELF выводит изображение PPM в стандартный поток. Открой терминал в папке загрузки.</p>
      <pre>chmod +x pixel.elf\n./pixel.elf &gt; pixel.ppm</pre>
      <p>Используй u32, i32 и bool. Доступны условные ветки и вызовы ранее объявленных функций. Без циклов и буферов. Не более 512 операций с учётом вызовов. Целые имеют 32 бита. Преобразования i32(x) и u32(x) сохраняют биты. Для / и % делитель должен быть ненулевым литералом или константой. Ctrl + Enter запускает сборку.</p>
    </details>`,true)
  $('draft').value=draft
  const gradient=$('gradient').getContext('2d')
  palette.forEach(([r,g,b],i)=>{
    gradient.fillStyle='rgb('+[r,g,b].join(',')+')'
    gradient.fillRect(i,0,1,1)
  })
  let field, wasm, elf
  const state=(message,valid)=>{
    for (const id of ['asWasm','asElf','apply']) $(id).disabled=!valid
    $('diagnostic').textContent=message
    $('diagnostic').classList.toggle('bad',!valid)
    $('result').hidden=!valid
  }
  function compile() {
    try {
      const tree=rasterTree(draft)
      field=renderNex(tree)
      wasm=emitWasm(tree)
      elf=emitRasterELF(tree)
      paint(field,$('result'))
      state('WASM '+wasm.length+' Б  ·  ELF '+number(elf.length)+' Б',true)
    } catch (e) {
      state(e.message,false)
    }
  }
  $('draft').oninput=e=>{
    draft=e.target.value
    state('Изменения ждут сборки',false)
  }
  $('draft').onkeydown=e=>{
    if ((e.ctrlKey||e.metaKey) && e.key==='Enter') {e.preventDefault();compile()}
  }
  $('reset').onclick=()=>{draft=LENS;$('draft').value=draft;compile()}
  $('compile').onclick=compile
  $('asWasm').onclick=()=>save(wasm,'pixel.wasm')
  $('asElf').onclick=()=>save(elf,'pixel.elf')
  $('asSource').onclick=()=>save(draft,'pixel.nex')
  $('viewCode').onclick=viewCode
  $('apply').onclick=()=>{
    install(field,vm.horizon,vm.law,-1)
    $('dialog').close()
    if (!reduced) play(1)
  }
  compile()
}
$('code').onclick=openStudio
