"""Offline corruption and power-cut tests on disposable Home images only."""
from pathlib import Path
import tempfile
import sys
from guest import Guest
sys.path.insert(0,'tools')
from mkhome import volume

START=1032*512
EXTENT=254*512
HEADER=2048
def off(g):
    g.cmd('off','POWER OFF')
    assert g.p.wait(timeout=4)==0

def memory(g):
    return int(g.cmd('mem',r'free (\d+) /').group(1))

with tempfile.TemporaryDirectory() as tmp:
    disk=Path(tmp)/'snap.img'
    disk.write_bytes(volume(dict(a='before',b='other',empty='')))
    def boot():
        return Guest(disk=disk,vga='none',ram=16)

    with boot() as g:
        base=memory(g)
        g.cmd('snapshot ../hidden','invalid snapshot name')
        g.cmd('snapshot alpha','snapshot 1 saved')
        g.cmd('write a after','saved revision 2')
        g.cmd('rm b','saved revision 3')
        g.cmd('write c present','saved revision 4')
        g.cmd('snapshot beta','snapshot 2 saved')
        g.cmd('snapshots','2  beta  r4  3 files  12 B')
        g.cmd('restore 0','choose a slot')
        g.cmd('restore 3','empty slot')
        assert memory(g)==base
        off(g)
    before=disk.read_bytes()
    with boot() as g:
        g.cmd('restore 1','saved revision 5')
        g.cmd('cat a','before')
        g.cmd('cat b','other')
        g.cmd('cat c','not found')
        g.cmd('ls','empty   0 B')
        off(g)
    after=disk.read_bytes()
    assert after[START:]==before[START:]
    with boot() as g:
        g.cmd('undo','saved revision 6')
        g.cmd('cat a','after')
        g.cmd('cat c','present')
        g.cmd('undo','saved revision 7')
        g.cmd('cat a','before')
        g.cmd('snapshot three','snapshot 3 saved')
        g.cmd('snapshot four','snapshot 4 saved')
        g.cmd('snapshot more','no free slot')
        g.cmd('forget 2','snapshot 2 removed')
        g.cmd('snapshot replace','snapshot 2 saved')
        off(g)

    # Interrupted restore before the final metadata sector is flushed.
    for prefix in (0,512,1536):
        torn=bytearray(after)
        torn[prefix:HEADER]=before[prefix:HEADER]
        disk.write_bytes(torn)
        with boot() as g:
            g.cmd('cat a','after')
            g.cmd('cat c','present')
            g.cmd('restore 1','saved revision 5')
            g.cmd('cat a','before')
            off(g)

    for offset in (0,HEADER-1,HEADER,HEADER+10):
        torn=bytearray(before)
        torn[START+offset]^=1
        disk.write_bytes(torn)
        with boot() as g:
            g.cmd('restore 1','damaged snapshot')
            g.cmd('snapshots','1  damaged')
            g.cmd('cat a','after')
            assert memory(g)==base
            off(g)
        assert disk.read_bytes()==torn
        with boot() as g:
            g.cmd('forget 1','snapshot 1 removed')
            g.cmd('restore 2','saved revision 5')
            g.cmd('cat c','present')
            off(g)
        assert disk.read_bytes()[START+EXTENT:]==before[START+EXTENT:]

    # Both sides of the packed-data boundary. Crosses the ATA transfer limit.
    files={f'f{i}':str(i%10)*8192 for i in range(15)}
    for extra in (0,1):
        files['z']='last'+'z'*(5116+extra)
        disk.write_bytes(volume(files))
        with boot() as g:
            if extra:
                g.cmd('snapshot large','exceeds 128000 bytes')
            else:
                g.cmd('snapshot large','snapshot 1 saved')
                g.cmd('write z new','saved revision 2')
                g.cmd('restore 1','saved revision 3')
                g.cmd('cat z','lastzzzz')
                assert memory(g)==base
            off(g)
        if extra: assert disk.read_bytes()==volume(files)
    with Guest(vga='none') as g:
        g.cmd('snapshot fail','disk required')
        off(g)
    print('PASS snapshots: isolation, restore, undo, torn metadata, CRC, size and memory')
