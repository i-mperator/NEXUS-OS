"""Compile unsaved drafts, preserve a running preview, and transfer validated state."""
from pathlib import Path
import re
import subprocess
import tempfile
import time
import zlib
from guest import Guest
from os_live import free,preview
from mkhome import volume

source='''fn update(p:buf,k:u32,t:u32,n:u32,h:u32)->u32 {
    if n==11 {write(p,4096,1);}
    if n==12 {while true {}}
    if k!=0 || h!=0 {write(p,4095,147);}
    write(p,4095,read(p,4095)+3);
    return 0;
}
fn paint(p:buf,x:u32,y:u32,t:u32)->u32 {
    return read(p,4095)+t;
}
'''
def keys(seq):
    for k in seq.split():
        g.key(k)

def click(x,y):
    global mouse
    at=(678+x,189+y)
    g.move(at[0]-mouse[0],at[1]-mouse[1])
    g.click()
    mouse=at

def sequence(pid):
    info=g.cmd('scene',rf'canvas pid={pid} frames=(\d+) preview crc=([0-9A-F]{{8}})')
    n=int(info[1])
    expected=bytes([(4*n-1)&255])*(160*96)
    assert zlib.crc32(expected)==int(info[2],16),(info[0],hex(zlib.crc32(expected)))
    return n

def done():
    keys('shift+esc')
    time.sleep(.28)
    assert free(g)==base
    g.cmd('off','POWER OFF')
    assert g.p.wait(timeout=4)==0
    assert path.read_bytes()==original

def screen(name,data,scale):
    assert g.screenshot('build/os/'+name+'.png')==(1024,768)
    rgb=Path(g.temp.name,'screen.ppm').read_bytes().split(b'\n',3)[3]
    lut=bytes(map(int,re.findall(r'\d+',Path('build/palette.h').read_text().split('{')[1])))
    width=320//scale
    for y in range(192//scale):
        row=b''.join(lut[v*3:v*3+3]*scale for v in data[y*width:(y+1)*width])
        for r in range(scale):
            start=((245+y*scale+r)*1024+686)*3
            assert row==rgb[start:start+320*3],(y,r)

with tempfile.TemporaryDirectory() as tmp:
    path=Path(tmp)/'drafts.img'
    files={'demo.nex':source,'large.nex':'fn x(n:u32)->u32 {return n;}'}
    files.update({f't{i}':'full' for i in range(30)})
    original=volume(files)
    path.write_bytes(original)
    with Guest(ram=16,disk=path) as g:
        base=free(g)
        mouse=(512,384)
        keys('f2 ret ctrl+r')
        g.expect('SKETCH ready=2 type=3')
        active=free(g)
        # Editor keystrokes and held keys must never be consumed by update.
        keys('spc left right')
        time.sleep(.16)
        assert sequence(2)>1
        g.cmd('pause 2','PAUSE pid=2')
        click(270,266)
        n=sequence(2)
        keys('ctrl+r')
        g.expect(f'SKETCH carry old=2 new=4 frame={n}\n')
        g.expect('KILL pid=2')
        g.expect('SKETCH ready=4 type=3')
        assert sequence(4)>n and free(g)==active
        keys('ctrl+home x ctrl+r')
        g.expect('SKETCH diagnostic offset=0')
        g.expect('EXIT pid=5 status=1')
        n=sequence(4)
        assert free(g)==active
        keys('ctrl+z')
        click(175,308)  # argument 11 traps before the first frame
        keys('ctrl+r')
        g.expect('fault 6 in demo.nex')
        g.expect('SKETCH failed=7 kept=4')
        assert sequence(4)>n and free(g)==active
        click(175,308)  # argument 12 loops, leaving the old preview intact
        keys('ctrl+r')
        g.expect('SKETCH test=9')
        time.sleep(.19)
        assert sequence(4)>n
        keys('ctrl+shift+r')
        g.expect('KILL pid=9')
        g.expect('KILL pid=4')
        g.expect('SKETCH closed')
        assert free(g)==base

        keys('ctrl+d ctrl+r')
        g.expect('SKETCH ready=11')
        click(185,26)   # debounce edits without moving the caret on a diagnostic
        keys('x')
        g.expect('SKETCH diagnostic offset=0')
        keys('backspace')
        g.expect('SKETCH ready=14')
        assert free(g)==active
        click(269,354)
        g.expect('STAGE focus pid=14')
        g.cmd('scene','pid=14 frames=\\d+ visible')
        keys('q')
        g.expect('KILL pid=14')
        keys('f2 down ret ctrl+r')
        g.expect('SKETCH number=10')
        g.expect('EXIT pid=16 status=0')
        keys('ctrl+l 4 2 9 4 9 6 7 2 9 6 ret backspace 5 ret')
        g.expect('SKETCH number=4294967295')
        g.expect('EXIT pid=18 status=0')
        g.screenshot('build/os/sketch-number.png')
        done()

    with Guest(ram=16,disk=path,wav=Path(tmp)/'sound.wav') as g:
        base=free(g)
        mouse=(512,384)
        g.move(-415,215)
        mouse=(97,599)
        keys('f12 end e ctrl+r')
        g.expect('SKETCH ready=2 type=3')
        time.sleep(.60)
        g.cmd('pause 2','PAUSE pid=2')
        n=int(g.cmd('scene',r'canvas pid=2 frames=(\d+) preview')[1])
        wasm=subprocess.check_output(['node','--input-type=module','-e',preview,'1',str(n),'-1','0'],
                                     input=Path('examples/beacons.nex').read_bytes(),timeout=8)
        screen('sketch',wasm,2)
        keys('f12 home e ctrl+r')
        g.expect('SKETCH frame=')
        g.expect('EXIT pid=4 status=0')
        time.sleep(.24)
        screen('sketch-frame',Path('build/os/eclipse.bin').read_bytes(),1)
        keys('f12 home down down down down down e ctrl+r')
        g.expect(f'SKETCH score={zlib.crc32(Path("build/os/polar.bin").read_bytes()):08X} bpm=76')
        g.expect('EXIT pid=6 status=0')
        g.cmd('music now','track orbit.nxm')
        time.sleep(.15)
        g.screenshot('build/os/sketch-music.png')
        click(270,355)
        g.expect('score 256 steps  bpm 76')
        g.cmd('music now','track polar.nxm')
        done()
    print('PASS sketch: unsaved edits, live state, auto-run, rollback on fault, cancellation, RGB, music and full Home')
