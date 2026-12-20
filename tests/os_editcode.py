"""Whole-line operations preserve code and cursor positions across redo."""
from pathlib import Path
import tempfile
import sys
from guest import Guest
sys.path.insert(0,'tools')
from home import versions
from mkhome import volume

def keys(seq):
    for k in seq.split():
        g.key(k)

with tempfile.TemporaryDirectory() as tmp:
    path=Path(tmp)/'indent.img'
    path.write_bytes(volume({'one.nex':'fn one()->u32 {}','large.nex':'a\n'*4096}))
    with Guest(disk=path,ram=16) as g:
        keys('f2 ret ctrl+end left ret ctrl+z ctrl+y r e t u r n spc 7 semicolon ctrl+ret')
        g.expect('result = 7\n')
        keys('f3 ctrl+a tab ctrl+z ctrl+y shift+tab ctrl+slash ctrl+s')
        g.expect('HOME commit=4\n')
        g.cmd('cat one.nex','// fn one')
        g.expect('// return 7;')
        keys('ctrl+slash ctrl+s')
        g.expect('HOME commit=5\n')
        keys('f2 down ret ctrl+a tab ctrl+slash ctrl+s')
        g.expect('HOME commit=6\n')
        g.cmd('off','POWER OFF')
        g.p.wait(timeout=4)
    state=versions(path)['live'].files
    assert state['one.nex']==b'fn one()->u32 {\n    return 7;\n}'
    assert state['large.nex']==b'a\n'*4096
    print('PASS code editing: smart newline, block indent, comments, redo cursor and full buffer')
