"""From the built-in NEX source to a complete GPU-free voyage on the guest."""
from pathlib import Path
import tempfile
import time
from guest import Guest
from os_live import compare,free
from mkhome import volume

source=Path('examples/beacons.nex').read_text()
with tempfile.TemporaryDirectory() as tmp:
    path=Path(tmp)/'old.img'
    old=volume({'beacons.nex':'keep','beacons.elf':'keep'})
    path.write_bytes(old)
    with Guest(disk=path,ram=16,wav=Path(tmp)/'sound.wav') as g:
        base=free(g)
        g.move(-471,127)
        g.key('f12')
        g.key('end')
        time.sleep(.22)
        g.screenshot('build/os/workshop-beacons.png')
        g.key('ret')
        g.expect(r'NEXC  beacons\.nex  \(n=1, RAM\)')
        g.expect('STAGE first pid=2')
        time.sleep(.36)
        g.screenshot('build/os/beacons.png')
        g.key('p')
        start=compare(g,source,1)
        g.key('p')
        limit=time.monotonic()+70
        n=0
        while n<435:
            assert time.monotonic()<limit,n
            time.sleep(.4)
            n=int(g.cmd('scene',r'canvas pid=2 frames=(\d+) visible')[1])
        g.key('p')
        last=compare(g,source,1)
        g.key('spc')
        g.key('p')
        time.sleep(.18)
        g.key('p')
        final=compare(g,source,1,last,16)
        g.screenshot('build/os/beacons-map.png')
        g.key('q')
        g.expect('KILL pid=2')
        for _ in range(3): g.key('esc')
        assert free(g)==base
        errors=g.cmd('music',r'bpm 104  underruns (\d+)\n')[1]
        g.cmd('off','POWER OFF')
        g.p.wait(timeout=4)
    assert path.read_bytes()==old
    print('PASS Beacons: QEMU/Wasm RGB',start,last,final,'RAM compilation and Home preserved, AC97 underruns',errors)
