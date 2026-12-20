"""Paint in ring 3, recover the editable animation, and boot its saved wallpaper."""
from pathlib import Path
import re
import struct
import subprocess
import tempfile
import time
import zlib
from guest import Guest
from os_live import free
from mkhome import volume
from home import versions

reference="""
import {readFileSync} from 'node:fs'
import {liveProgram,keys} from './build/sdk/core/live.mjs'
const app=liveProgram(readFileSync('examples/glass.nex','utf8'))
const click=(x,y)=>128|(x<<8)|(y<<16)
function emit(frame){process.stdout.write(app.document);process.stdout.write(frame)}
emit(app.next())
for (const k of [keys.reset,click(106,37),keys.enter,click(7,4),click(40,67)|keys.drag,
                 keys.duplicate,keys.undo,keys.undo]) app.next(k)
emit(app.next())
"""
raw=subprocess.check_output(['node','--input-type=module','-e',reference],timeout=5)
size=3144
unit=size+15360
assert len(raw)==unit*2
plain,first,art,second=raw[:size],raw[size:unit],raw[unit:unit+size],raw[unit+size:]
assert art[:8]==b'NXA1\x20\x18\x04\x00' and first!=second
assert art[72:840]==art[840:1608] and art[72:840].count(12)==44
default=bytes(map(int,re.findall(r'\d+',Path('build/palette.h').read_text().split('{')[1])))
rgb=b''.join(art[i:i+3][::-1] for i in range(8,72,4))+default[48:]

def keys(seq):
    for k in seq.split(): g.key(k)

def move(x,y):
    global mouse
    at=(189+4*x+1,178+4*y+1)
    g.move(at[0]-mouse[0],at[1]-mouse[1])
    mouse=at

def screen(name):
    time.sleep(.28)
    assert g.screenshot('build/os/'+name+'.png')==(1024,768)
    return Path(g.temp.name,'screen.ppm').read_bytes().split(b'\n',3)[3]

def verify(name,pixels):
    data=screen(name)
    for y in range(96):
        row=b''.join(rgb[3*v:3*v+3]*4 for v in pixels[y*160:y*160+160])
        for r in range(4):
            start=((178+4*y+r)*1024+189)*3
            assert data[start:start+640*3]==row,(name,y,r)

def shut():
    g.cmd('off','POWER OFF')
    assert g.p.wait(timeout=4)==0

def close():
    start=g.pos
    keys('q')
    g.expect('KILL pid=2')
    assert 'fault ' not in g.log[start:g.pos]

def wallpaper():
    for _ in range(30):
        m=g.cmd('scene',r'canvas pid=2 frames=(\d+) background crc=([0-9A-F]{8})')
        if int(m[1])>1: break
        time.sleep(.08)
    t=int(m[1])-1
    assert t>0
    base=72+(t//6%4)*768
    rows=[]
    for y in range(24):
        row=bytes(16)+b''.join(bytes([v])*4 for v in art[base+y*32:base+(y+1)*32])+bytes(16)
        rows.extend([row]*4)
    assert zlib.crc32(b''.join(rows))==int(m[2],16)

with tempfile.TemporaryDirectory() as tmp:
    path=Path(tmp)/'glass.img'
    wav=Path(tmp)/'glass.wav'
    kept={'glass.nex':b'fn f()->u32{return 6123;}','glass1.nxa':b'keep','glass.elf':b'leave me'}
    path.write_bytes(volume(kept))
    with Guest(ram=16,disk=path,wav=wav,rtc='2026-12-20T21:16:00') as g:
        mouse=(512,384)
        move(-30,20)
        keys('f12 end up up')
        screen('glass-studio')
        keys('ret')
        g.expect('STAGE first pid=2')
        verify('glass',first)
        keys('ctrl+s')
        g.expect('OFFER saved=glass2.nxa pid=2 bytes=3144')
        keys('r')
        move(106,37)
        g.click()
        keys('ret p')
        g.expect('PAUSE pid=2')
        move(7,4)
        g.button(True)
        move(40,67)
        g.button(False)
        move(-30,20)
        keys('p')
        g.expect('RESUME pid=2')
        time.sleep(.28)
        for key in ['ctrl+d','ctrl+z','ctrl+y']:
            g.key(key)
            time.sleep(.12)
        verify('glass-drawn',second)
        keys('ctrl+shift+s d u s k ret')
        g.expect('OFFER saved=dusk.nxa pid=2 bytes=3144')
        keys('b')
        g.expect('WALL pid=2')
        keys('f6 ret')
        g.expect('HOME commit=4')
        keys('shift+esc')
        time.sleep(.72)
        g.cmd('music','underruns 0\n')
        shut()
    files=versions(path)['live'].files
    assert all(files[k]==v for k,v in kept.items())
    assert files['glass2.nxa']==plain and files['dusk.nxa']==art
    assert files['desktop.cfg']==b'NXP3 0 0 1 40 1 orbit 0 dusk.nxa'
    with Guest(ram=16,disk=path,rtc='2026-12-20T21:16:00') as g:
        g.expect('ART load=dusk.nxa compiler=1')
        g.expect('WALL pid=2')
        g.expect('STAGE first pid=2')
        mouse=(512,384)
        move(-30,20)
        wallpaper()
        keys('f2 end up')
        screen('glass-files')
        keys('ret')
        g.expect('STAGE focus pid=2')
        g.cmd('ps','1 active')
        keys('r')
        time.sleep(.18)
        # Replacing a managed wallpaper may discard an unedited system
        # instance, but must not silently kill the user's pending stroke.
        keys('f6 left')
        g.expect('WALL pid=0')
        g.cmd('ps','1 active')
        keys('ctrl+f12 ctrl+s')
        g.expect('OFFER saved=dusk.nxa pid=2 bytes=3144')
        close()
        g.cmd('ps','0 active')
        shut()
    files=versions(path)['live'].files
    assert files['dusk.nxa']==art[:72]+bytes(768)+art[840:]
    assert files['glass2.nxa']==plain
    # Invalid files keep the other preferences. Even an ELF header
    # behind this extension can never select an executable on boot.
    def patch(index,value):
        d=bytearray(art)
        d[index]=value
        return d
    bad=[b'',plain[:-1],art+b'!',patch(0,0),patch(4,64),patch(5,25),patch(6,5),patch(7,3),patch(11,1),
         patch(71,255),patch(72,16),patch(3143,255),Path('build/os/fault.elf').read_bytes()]
    files={f'b{i}.nxa':v for i,v in enumerate(bad)}
    files['desktop.cfg']='NXP3 1 0 0 23 0 orbit 0 b12.nxa'
    path.write_bytes(volume(files))
    with Guest(ram=16,disk=path) as g:
        g.expect('ART invalid b12.nxa')
        assert 'MUSIC volume=23' in g.log and 'PREFS theme=1' in g.log
        base=free(g)
        keys('f2')
        for i in range(len(bad)):
            keys('ret' if not i else 'down ret')
            g.expect(f'ART invalid b{i}.nxa')
        keys('shift+ret')
        g.expect('ART invalid b12.nxa')
        g.cmd('ps','0 active')
        assert free(g)==base and 'EXEC pid=' not in g.log
        shut()
    # Quick search and the old disk must open the ROM editor, including
    # on a full disk and in the presence of a conflicting local source.
    files={'sun.nxa':plain,**kept,**{f't{i}':'x' for i in range(28)}}
    path.write_bytes(volume(files))
    with Guest(ram=16,disk=path) as g:
        base=free(g)
        keys('ctrl+k s u n ret')
        g.expect('ART load=sun.nxa compiler=1')
        g.expect('STAGE first pid=2')
        g.cmd('write sun.nxa changed','saved revision 2')
        keys('r')
        time.sleep(.18)
        keys('ctrl+s')
        g.cmd('ls','revision 2')
        g.cmd('rm t0','saved revision 3')
        keys('ctrl+shift+s x ret')
        g.expect('OFFER saved=x.nxa pid=2 bytes=3144')
        close()
        assert free(g)==base
        shut()
    files=versions(path)['live'].files
    assert files['sun.nxa']==b'changed' and files['x.nxa']==plain[:72]+bytes(768)+plain[840:]
print('PASS Vitrazh: every RGB pixel, mirrored strokes, live music, disk, boot, recovery, invalid files and full Home')
