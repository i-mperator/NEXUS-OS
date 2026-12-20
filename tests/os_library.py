"""Fresh applications on an older Home, without replacing user projects."""
from pathlib import Path
import tempfile
import time
import subprocess
import sys
from guest import Guest
sys.path.insert(0,'tools')
from home import versions
from mkhome import volume

def memory(g):
    return int(g.cmd('mem',r'free (\d+) /').group(1))
def off(g):
    g.cmd('off','POWER OFF')
    g.p.wait(timeout=4)
symbols=subprocess.check_output(['nm','build/os/kernel.elf'],text=True).splitlines()
addr=next(int(s.split()[0],16) for s in symbols if s.endswith(' field'))
with tempfile.TemporaryDirectory() as tmp:
    path=Path(tmp)/'old.img'
    old=volume({'orbit.nex':'my work','orbit2.elf':b'important'})
    path.write_bytes(old)
    with Guest(disk=path,ram=16) as g:
        base=memory(g)
        g.cmd('demo','demo orbit 104')
        g.cmd('demo fib 20','result = 6765')
        g.expect('EXIT .*status=0')
        g.key('f12')
        g.move(-405,180)
        time.sleep(.28)
        g.screenshot('build/os/library.png')
        g.key('ret')
        g.expect('frame 320x192')
        g.expect('EXIT .*status=0')
        time.sleep(.28)
        g.screenshot('build/os/eclipse.png')
        capture=Path(tmp)/'screen.bin'
        g.call('pmemsave',val=addr,size=61440,filename=str(capture))
        assert capture.read_bytes()==Path('build/os/eclipse.bin').read_bytes()
        g.key('esc')
        g.key('esc')
        g.key('esc')
        assert memory(g)==base
        g.cmd('demo orbit 110','score 256 steps  bpm 110')
        g.cmd('ls','revision 1')
        off(g)
    assert path.read_bytes()==old
    with Guest(disk=path) as g:
        for k in ('f12','down','e','ctrl+s'): g.key(k)
        g.expect('HOME commit=2')
        g.cmd('ls','orbit3.nex')
        off(g)
    result=versions(path)['live'].files
    assert result=={'orbit.nex':b'my work','orbit2.elf':b'important',
                    'orbit3.nex':Path('build/sdk/examples/orbit.nex').read_bytes()}
    # A full Home must still allow RAM-only compilation.
    old=volume({f'm{i}':'full' for i in range(32)})
    path.write_bytes(old)
    with Guest(disk=path,vga='none',ram=16) as g:
        g.cmd('demo fib 30','result = 832040')
        off(g)
    assert path.read_bytes()==old
    print('PASS workshop: ROM demos on old and full disks, exact preview and safe editable copy')
