"""Desktop NEX programs, independent audio, focus, boot provenance and teardown."""
from pathlib import Path
import tempfile
import time
import zlib
from guest import Guest
from os_live import free
from mkhome import volume
from home import versions

probe='''
fn update(p:buf,k:u32,t:u32,seed:u32,held:u32,music:u32)->u32 {
    if k>>24==1 && t>0 {
        if (k&0xffffff)!=0 || held!=0 {write(p,0,100);}
        write(p,1,1);
        if music!=0 {write(p,1,2);}
    }
    return 0;
}
fn paint(p:buf,x:u32,y:u32,t:u32)->u32 {return read(p,0)+read(p,1);}
'''
def end(g):
    g.cmd('off','POWER OFF')
    assert g.p.wait(timeout=4)==0

def frame(g,pid):
    m=g.cmd('scene',rf'canvas pid={pid} frames=(\d+) background crc=([0-9A-F]{{8}})')
    return int(m[1]),int(m[2],16)

def color(g,pid,index):
    goal=zlib.crc32(bytes([index])*15360)
    start=frame(g,pid)[0]
    deadline=time.monotonic()+4
    while time.monotonic()<deadline:
        time.sleep(.10)
        n,crc=frame(g,pid)
        if n>start and crc==goal: return
    raise AssertionError((index,hex(goal),hex(crc)))

def save(g,n):
    g.key('f6')
    g.key('ctrl+s')
    g.expect(f'HOME commit={n}\n')

with tempfile.TemporaryDirectory() as tmp:
    path=Path(tmp)/'background.img'
    wav=Path(tmp)/'sound.wav'
    old={'pulse.nex':'my work','pulse.elf':'keep'}
    path.write_bytes(volume(old))
    # AC97 reserves DMA pages only on hosts configured with audio.
    with Guest(ram=16,disk=path) as g:
        silent=free(g)
        end(g)
    with Guest(ram=16,disk=path,wav=wav) as g:
        baseline=free(g)
        g.move(-471,127)
        g.key('f8')
        g.key('a')
        g.expect('ALBUM on')
        g.key('v')
        g.expect('WALL pid=2')
        g.expect('STAGE first pid=2')
        a=frame(g,2)
        time.sleep(.84)
        g.screenshot('build/os/pulse.png')
        b=frame(g,2)
        assert b[0]>a[0] and b[1]!=a[1]
        g.key('f6')
        time.sleep(.3)
        g.screenshot('build/os/pulse-settings.png')
        save(g,2)
        g.cmd('music','underruns 0\n')
        g.key('left')
        g.expect('KILL pid=2')
        assert free(g)==baseline
        end(g)
    files=versions(path)['live'].files
    assert files['desktop.cfg']==b'NXP3 0 0 1 40 1 orbit 1 pulse'
    assert all(files[k]==v.encode() for k,v in old.items())
    # No audio hardware. Rebuild only the ROM source, then release the
    # wallpaper's process and bitmap as soon as a static theme is selected.
    with Guest(ram=16,disk=path) as g:
        g.expect('STAGE first pid=2')
        frame(g,2)
        g.key('f6')
        g.key('right')
        g.expect('KILL pid=2')
        g.expect('WALL pid=0')
        g.cmd('scene','no canvases')
        assert free(g)==silent
        g.key('v')
        g.expect('STAGE first pid=4')
        g.key('left')
        g.expect('KILL pid=4')
        assert free(g)==silent
        g.cmd('demo beacons 0','STAGE first pid=6')
        g.key('b')
        g.expect('WALL pid=6')
        frame(g,6)
        save(g,3)
        g.key('ctrl+f12')
        g.key('b')
        g.expect('WALL pid=0')
        g.key('q')
        g.expect('KILL pid=6')
        assert free(g)==silent
        end(g)
    assert versions(path)['live'].files['desktop.cfg']==b'NXP3 0 0 1 40 1 orbit 1 beacons'
    # Even an identically named program compiled from Home is session-only.
    path.write_bytes(volume({'pulse.nex':probe}))
    with Guest(ram=16,disk=path,wav=wav) as g:
        baseline=free(g)
        g.cmd('build pulse.nex 1','STAGE first pid=2')
        g.key('b')
        g.expect('WALL pid=2')
        color(g,2,2)
        g.key('f3')
        g.key('w',hold=350)
        g.key('spc')
        g.key('f9')
        g.expect('MUSIC stopped')
        color(g,2,1)
        g.key('f9')
        g.expect('MUSIC playing')
        color(g,2,2)
        g.cmd('music 0','volume 0')
        color(g,2,1)
        g.key('shift+esc')
        save(g,3)
        g.cmd('kill 2','stopped #2')
        g.cmd('scene','no canvases')
        assert free(g)==baseline
        end(g)
    assert versions(path)['live'].files['desktop.cfg']==b'NXP1 0 0 1 0 1'
    # Arbitrary names in a hand-written preference must never run a program.
    path.write_bytes(volume({'desktop.cfg':'NXP3 0 0 1 40 1 orbit 0 own.elf','own.elf':'data'}))
    with Guest(ram=16,disk=path) as g:
        assert 'PREFS invalid' in g.log
        g.cmd('scene','no canvases')
        assert 'EXEC pid=' not in g.log
    print('PASS desktop scenes: music levels, pause, silent boot, focus, ROM provenance and page reclamation')
