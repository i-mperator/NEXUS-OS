"""Play a duet on two isolated compilers, verify pixels and export the recorded notes."""
from pathlib import Path
import array
import subprocess
import tempfile
import time
import wave
import zlib
from guest import Guest
from os_instrument import tone,empty,poweroff
from os_live import free
from mkhome import volume
from home import versions

def keys(seq):
    for k in seq.split(): g.key(k)

def ready():
    pid=g.expect(r'STAGE first pid=(\d+)\n')[1]
    peer=g.cmd('ps '+pid,r'peer=(\d+) sent=')[1]
    assert peer!='0' and pid!=peer
    return pid,peer

def exchanged(count):
    deadline=time.monotonic()+3
    while time.monotonic()<deadline:
        info=g.cmd('pair',r'sent (\d+) / (\d+)\n')
        if int(info[1])==int(info[2])==count: return
        time.sleep(.025)
    raise AssertionError(g.log[-650:])

def pause():
    g.key('p')
    g.expect('PAUSE pid='+pid)
    time.sleep(.13)
    match=g.cmd('scene',r'frames=(\d+) paused crc=([0-9A-F]{8})')
    return int(match[1]),int(match[2],16)

def resume():
    g.key('p')
    g.expect('RESUME pid='+pid)
    time.sleep(.15)

def compare(n,crc,event=-1):
    js="""
    import {readFileSync} from 'node:fs'
    import {liveProgram} from './build/sdk/core/live.mjs'
    import {parse} from './build/sdk/core/frontend.mjs'
    import {emitWasm,detachedChannel} from './build/sdk/core/emit.mjs'
    const [n,event]=process.argv.slice(1).map(Number)
    const source=key=>readFileSync('examples/'+key+'.nex','utf8')
    const module=new WebAssembly.Module(emitWasm(parse(source('harmony'))))
    const {chord}=new WebAssembly.Instance(module,{nexus:detachedChannel}).exports
    let response,offered=new Uint8Array(16)
    const app=liveProgram(source('harp'),1,{
        peer:()=>11,
        send:v=>{response=chord(v&7,v>>8,8);return 1},
        recv_or:()=>response,phrase:v=>{offered=v;return 1}
    })
    let view
    for(let i=0;i<n;i++) view=app.next(i===event?0x02000010:0)
    process.stdout.write(view)
    process.stdout.write(offered)
    """
    raw=subprocess.check_output(['node','--input-type=module','-e',js,str(n),str(event)],timeout=6)
    assert len(raw)==15376 and zlib.crc32(raw[:-16])==crc,(n,event,hex(crc),hex(zlib.crc32(raw[:-16])))
    return raw[-16:]

def closed(expected):
    g.key('q')
    g.expect(f'PAIR closed={pid},{peer} sent={expected},{expected}\n')
    g.expect(f'EXIT pid={peer} status=0')
    g.cmd('ps','0 active')
    assert free(g)==base

with tempfile.TemporaryDirectory() as tmp:
    path=Path(tmp)/'harp.img'
    wav=Path(tmp)/'harp.wav'
    old={'harp.nex':'keep','harmony.nex':'also keep'}
    path.write_bytes(volume(old))
    with Guest(ram=16,disk=path) as g:
        base=free(g)
        g.cmd('pair @harp @harmony 1','PAIR ready=')
        pid,peer=ready()
        start,crc=pause()
        assert not any(compare(start,crc))
        keys('spc 1')
        resume()
        after,crc=pause()
        bar=compare(after,crc,start)
        assert [x for x in bar if x]==[192]
        exchanged(1)
        keys('ctrl+s')
        g.expect('MUSIC take take1.nxm bpm=104')
        keys('ctrl+s')
        g.expect('HOME commit=2')
        keys('h')
        g.expect('STAGE focus pid='+pid)
        # An abnormal end of the service must leave a usable solo instrument.
        g.cmd('kill '+peer,'stopped #'+peer)
        g.cmd('pair','no channels')
        keys('r')
        resume()
        keys('spc 3')
        time.sleep(.15)
        keys('ctrl+s')
        g.expect('MUSIC take take2.nxm bpm=104')
        keys('ctrl+s')
        g.expect('HOME commit=3')
        keys('h q')
        g.expect('KILL pid='+pid)
        assert free(g)==base
        poweroff(g)
    files=versions(path)['live'].files
    assert files['take1.nxm']==b'NXM1\n104\n'+bar.hex().upper().encode()+b'\n'
    assert [x for x in bytes.fromhex(files['take2.nxm'][9:].decode()) if x]==[32]

    with Guest(disk=path,ram=16) as g:
        keys('f12 end up shift+e ctrl+s')
        g.expect('HOME commit=4')
        keys('esc f12 e ctrl+s')
        g.expect('HOME commit=5')
        poweroff(g)
    files=versions(path)['live'].files
    for k in ['harp','harmony']:
        assert files[k+'.nex']==old[k+'.nex'].encode()
        assert files[k+'2.nex']==Path('examples/'+k+'.nex').read_bytes()

    # Start recording immediately on H. Space must not pause the backing
    # track even if the two native compilations are still in flight.
    path.write_bytes(volume({**old,'orbit.nxm':empty}))
    with Guest(disk=path,wav=wav,ram=16) as g:
        base=free(g)
        keys('f8 h spc')
        pid,peer=ready()
        g.cmd('music','music on  volume 40')
        keys('1')
        time.sleep(.36)
        g.cmd('music queue',r'target 2  queued [0-2]  block 20 ms  underruns 0\n')
        g.move(189+4*70-512,178+4*40-384)
        g.click()
        exchanged(2)
        keys('spc ctrl+s')
        g.expect('MUSIC take take1.nxm bpm=97')
        keys('ctrl+z h')
        g.expect('STAGE focus pid='+pid)
        g.cmd('music','underruns 0\n')
        keys('b f6 ctrl+s')
        g.expect('HOME commit=2')
        time.sleep(.20)
        g.cmd('music queue',r'target 5  queued \d+  block 20 ms  underruns 0\n')
        g.cmd('scene',r'frames=\d+ background')
        keys('ctrl+f12')
        closed(2)
        poweroff(g)
    with wave.open(str(wav)) as f:
        samples=array.array('h',f.readframes(f.getnframes()))[::2]
        start=next(i for i,s in enumerate(samples) if abs(s)>50)
        segment=samples[start:start+4800]
        assert min(tone(segment,392),tone(segment,587.33))>5*max(tone(segment,440),tone(segment,523),10)
    files=versions(path)['live'].files
    assert set(files)=={*old,'orbit.nxm','desktop.cfg'}
    assert files['desktop.cfg'].endswith(b' orbit.nxm 0 harp')
    with Guest(disk=path,ram=16) as g:
        pid,peer=ready()
        g.cmd('scene',r'frames=\d+ background')
        keys('ctrl+f12 8')
        exchanged(1)
        keys('q')
        g.expect(f'EXIT pid={peer} status=0')
        g.cmd('ps','0 active')
        poweroff(g)
    # A full volume still allows an instrument to start from the workshop.
    full=volume({f'm{i}':'full' for i in range(32)})
    path.write_bytes(full)
    with Guest(ram=16,disk=path) as g:
        base=free(g)
        keys('f12 end up ret')
        pid,peer=ready()
        keys('q')
        g.expect(f'EXIT pid={peer} status=0')
        keys('esc esc esc')
        assert free(g)==base
        poweroff(g)
    assert path.read_bytes()==full
    print('PASS harp: guest vs Wasm, fifths at 392/587 Hz, recording, solo fallback, templates, wallpaper, full Home')
