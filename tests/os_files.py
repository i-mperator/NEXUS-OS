"""Use the actual file manager and editor on a private Home disk."""
import sys
import tempfile
import time
from pathlib import Path
from guest import Guest
sys.path.insert(0,'tools')
from home import versions
from mkhome import volume

def keys(seq):
    for k in seq.split():
        g.key(k)
def name(value):
    for c in value:
        g.key({'.':'dot',' ':'spc'}.get(c,c))
    g.key('ret')
def saved(n):
    g.expect(f'HOME commit={n}\\n')

with tempfile.TemporaryDirectory() as tmp:
    path=Path(tmp)/'files.img'
    files={'a.txt':'abc','b.txt':'original','keep.elf':b'personal binary'}
    files.update({f'x{i}.nex':'fn f()->u32 {return 1;}' for i in range(10)})
    path.write_bytes(volume(files))
    with Guest(disk=path,ram=16) as g:
        g.move(-471,127)
        keys('f2 ret ctrl+end x f2 r')
        name('b.txt')
        g.screenshot('build/os/occupied.png')
        keys('ctrl+a')
        name('c.txt')
        saved(2)
        keys('f3 ctrl+s')
        saved(3)
        g.cmd('cat c.txt','abcx')
        # A stale prompt cannot rename a newer version.
        keys('f2 r')
        g.cmd('write c.txt remote','saved revision 4')
        name('other.txt')
        keys('esc f3 y ctrl+s')
        g.cmd('ls','revision 4')
        # Save a copy, keeping the cursor and the undo chain. A new NEX
        # document must not claim a pre-existing executable of the same stem.
        keys('ctrl+shift+s')
        name('keep.nex')
        keys('ctrl+a')
        name('mine.nex')
        saved(5)
        keys('ctrl+z ctrl+s')
        saved(6)
        g.cmd('cat mine.nex','abcx')
        keys('ctrl+shift+n')
        name('bad name')
        keys('ctrl+a')
        name('test.nex')
        keys('x y ctrl+s')
        saved(7)
        keys('f2 end')
        time.sleep(2.4)
        g.screenshot('build/os/files-page.png')
        keys('home')
        g.screenshot('build/os/files.png')
        keys('n')
        g.screenshot('build/os/create.png')
        keys('esc n ret z ctrl+s')
        saved(8)
        g.cmd('off','POWER OFF')
        g.p.wait(timeout=4)
    remaining=versions(path)['live'].files
    assert 'a.txt' not in remaining and 'other.txt' not in remaining
    assert 'keep.nex' not in remaining and remaining['keep.elf']==b'personal binary'
    assert remaining['c.txt']==b'remote' and remaining['b.txt']==b'original'
    assert remaining['mine.nex']==b'abcx' and remaining['test.nex']==b'xy'
    assert remaining['note1.txt']==b'z'
    print('PASS files: rename dirty, stale prompt, name collisions, NEX drafts, copy undo and persistence')
