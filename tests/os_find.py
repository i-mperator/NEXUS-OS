"""Find and replace real UTF-8 bytes, including wrapped and full documents."""
from pathlib import Path
import tempfile
import time
import sys
from guest import Guest
sys.path.insert(0,'tools')
from home import versions
from mkhome import volume

def keys(seq):
    for k in seq.split():
        g.key(k)
def saved(n):
    g.expect(f'HOME commit={n}\\n')

with tempfile.TemporaryDirectory() as tmp:
    path=Path(tmp)/'find.img'
    first='я'*65+'a'*66+'\nмир и мир\nмир'
    files={'words.txt':first,'big.txt':'a'*8192,'lens.nex':Path('build/sdk/examples/lens.nex').read_text()}
    path.write_bytes(volume(files))
    with Guest(disk=path,ram=16) as g:
        g.move(-471,127)
        keys('f2 ret ctrl+spc ctrl+f v b h ret esc r j l ctrl+s')
        saved(2)
        g.cmd('cat words.txt','мир и код')
        keys('ctrl+h ctrl+a v b h tab r j l ctrl+ret ctrl+s')
        saved(3)
        g.cmd('cat words.txt','код и код')
        keys('ctrl+z ctrl+s')
        saved(4)
        g.cmd('cat words.txt','мир и код')
        keys('ctrl+y ctrl+g 2 ret ctrl+spc t ctrl+s')
        saved(5)
        keys('f2 down ret ctrl+h ctrl+a a tab ctrl+a b b ctrl+ret esc ctrl+end backspace ctrl+s')
        saved(6)
        keys('f2 down ret ctrl+f ctrl+a r e t u r n')
        time.sleep(2.4)
        g.screenshot('build/os/search.png')
        keys('shift+ret esc ctrl+c ctrl+n ctrl+v ctrl+s')
        saved(7)
        g.cmd('off','POWER OFF')
        g.p.wait(timeout=4)
    data=versions(path)['live'].files
    assert data['big.txt']==b'a'*8191
    assert data['words.txt']==first.replace('мир','код').replace('\nкод и','\ntкод и').encode()
    assert data['note1.txt']==b'return'
    print('PASS search: UTF-8 find, copy, replace-all, undo/redo, wrapped goto, 8192-byte overflow')
