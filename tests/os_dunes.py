"""Run an interactive NEX workshop sample with real guest audio and a full disk."""
from pathlib import Path
import tempfile
import time
from guest import Guest
from os_live import compare,free
from mkhome import volume

source=Path('examples/dunes.nex').read_text()
with tempfile.TemporaryDirectory() as tmp:
    path=Path(tmp)/'old.img'
    old=volume({f'm{i}':'full' for i in range(32)})
    path.write_bytes(old)
    with Guest(disk=path,ram=16,wav=Path(tmp)/'sound.wav') as g:
        base=free(g)
        g.move(-471,127)
        g.cmd('demo dunes','STAGE first pid=2')
        time.sleep(3.35)
        g.screenshot('build/os/dunes.png')
        g.key('p')
        frame=compare(g,source,5)
        g.key('ret')
        g.key('right')
        g.key('p')
        time.sleep(.34)
        g.key('p')
        after=compare(g,source,5,frame,32|2)
        g.key('q')
        g.expect('KILL pid=2')
        assert free(g)==base
        underruns=g.cmd('music',r'music on  volume 40  bpm 104  underruns (\d+)\n')[1]
        g.key('f12')
        for _ in range(4): g.key('down')
        g.screenshot('build/os/workshop-dunes.png')
        g.key('ret')
        g.expect('STAGE first pid=4')
        g.key('q')
        g.key('esc')
        g.key('esc')
        g.key('esc')
        assert free(g)==base
        g.cmd('off','POWER OFF')
        g.p.wait(timeout=4)
    assert path.read_bytes()==old
    print('PASS Dunes: exact guest/Wasm RGB on frames',frame,after,'full Home preserved, AC97 underruns',underruns)
