"""Interleave builds and disk changes. Only the two relevant files matter."""
from pathlib import Path
import tempfile
from guest import Guest
from os_live import free
from mkhome import volume
from home import versions


def hold(name,pid):
    g.send(f'build {name}.nex\npause {pid}\n')
    g.expect(f'PAUSE pid={pid}\n')

def finish(pid,status):
    g.expect(f'EXIT pid={pid} status={status}')

with tempfile.TemporaryDirectory() as tmp:
    path=Path(tmp)/'concurrent.img'
    source=Path('examples/beacons.nex').read_bytes()
    scalar='fn f()->u32{return 27;}'
    files={'a.nex':source,'b.nex':scalar,'c.nex':source,'d.nex':source,
           'z.nex':scalar,'z.elf':b'\x7fBROKENN'+bytes(160)}
    path.write_bytes(volume(files))
    with Guest(ram=16,vga='none',disk=path) as g:
        base=free(g)
        hold('a',1)
        g.cmd('build b.nex','built b.elf')
        finish(2,0)
        g.cmd('write notes between','saved revision')
        g.cmd('resume 1','built a.elf')
        finish(1,0)
        assert base==free(g)
        hold('c',3)
        g.cmd('write c.elf handwritten','saved revision')
        g.cmd('resume 3','build: destination changed')
        finish(3,1)
        hold('d',4)
        g.cmd('mv d.nex next.nex','saved revision')
        g.cmd('resume 4','build: source changed')
        finish(4,1)
        hold('a',5)
        g.cmd('build a.nex','built a.elf')
        finish(6,0)
        g.cmd('resume 5','build: destination changed')
        finish(5,1)
        g.cmd('build z.nex','build: destination in use')
        g.cmd('run nexc','use build FILE')
        finish(7,1)
        assert base==free(g)
        g.cmd('off','POWER OFF')
        g.p.wait(timeout=4)
    state=versions(path)['live'].files
    assert state['z.elf']==files['z.elf'] and state['c.elf']==b'handwritten'
    assert 'd.elf' not in state and state['next.nex']==source
    assert all(state[name].startswith(b'\x7fELF') for name in ('a.elf','b.elf'))
    print('PASS concurrent NEXC: independent builds, stale targets and sources, ungranted compiler')
