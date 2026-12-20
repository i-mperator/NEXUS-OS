"""Destructive cases use temporary images only."""
from pathlib import Path
import tempfile
import subprocess
from guest import Guest


def off(g):
    g.cmd('off','POWER OFF')
    assert g.p.wait(timeout=4)==0


with tempfile.TemporaryDirectory() as tmp:
    path=Path(tmp)/'test.img'
    subprocess.run(['python3','tools/mkhome.py',str(path)],check=True)
    with Guest(disk=path) as g:
        g.cmd('write memo FIRST','saved revision 2')
        g.cmd('write memo SECOND','saved revision 3')
        g.cmd('write ../bad nope','invalid name')
        off(g)
    written=path.read_bytes()
    with Guest(disk=path) as g:
        g.cmd('cat memo','SECOND')
        g.cmd('undo','saved revision 4')
        g.cmd('cat memo','FIRST')
        g.cmd('mv memo notes.txt','already exists')
        g.cmd('mv memo letter','saved revision 5')
        g.cmd('rm letter','saved revision 6')
        g.cmd('cat letter','not found')
        g.cmd('undo','saved revision 7')
        off(g)
    with Guest(disk=path) as g:
        g.cmd('cat letter','FIRST')
        off(g)
    # Generation 3 uses slot 0, file 4, bank 0.
    for offset in [20,2040,4096+4*16384]:
        damaged=bytearray(written)
        damaged[offset]^=0x40
        path.write_bytes(damaged)
        with Guest(disk=path) as g:
            assert 'generation=2 copies=1' in g.log
            g.cmd('cat memo','FIRST')
            g.cmd('write memo repaired','saved revision 3')
            off(g)
        with Guest(disk=path) as g:
            g.cmd('cat memo','repaired')
            off(g)
    blank=b'X'*1048576
    path.write_bytes(blank)
    with Guest(disk=path) as g:
        assert 'writes disabled' in g.log
        g.cmd('write memo no','read-only')
        off(g)
    assert path.read_bytes()==blank
    with Guest() as g:
        g.cmd('ls','home RAM')
        g.cmd('write note temporary','saved revision 2')
        g.cmd('cat note','temporary')
        off(g)
    print('PASS Home: persistence, undo, rename, delete, torn slots, corrupt body, invalid volume, RAM')
