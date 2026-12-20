"""Route actual PS/2 input through editor selection, UTF-8 and edit history."""
from pathlib import Path
import tempfile
import time
import subprocess
import sys
from guest import Guest
sys.path.insert(0,'tools')
from home import versions

with tempfile.TemporaryDirectory() as tmp:
    path=Path(tmp)/'editor.img'
    subprocess.run(['python3','tools/mkhome.py',str(path)],check=True)
    with Guest(disk=path) as g:
        def keys(seq):
            for k in seq.split():
                g.key(k)
        keys('f2 down down ret')
        time.sleep(.25)
        g.screenshot('build/os/editor.png')
        # Select the first two ASCII characters of the source with the pointer.
        g.move(328-512,264-384)
        g.button(True)
        g.move(18,0)
        g.button(False)
        keys('ctrl+c ctrl+n ctrl+v ret ctrl+spc shift+g h b d t n')
        keys('shift+left shift+left ctrl+x ctrl+z ctrl+y ctrl+v ctrl+end ctrl+s')
        g.expect('HOME commit=2')
        keys('ctrl+a ctrl+c ctrl+n ctrl+v ctrl+home shift+end ctrl+x ctrl+s')
        g.expect('HOME commit=3')
        keys('ctrl+z ctrl+shift+z ctrl+z ctrl+s')
        g.expect('HOME commit=4')
        keys('ctrl+a ctrl+x ctrl+z ctrl+spc x ctrl+y ctrl+s')
        g.expect('HOME commit=5')
        g.cmd('cat note1.txt','Привет')
        g.cmd('off','POWER OFF')
        g.p.wait(timeout=4)
    data=versions(path)
    assert data['live'].files['note1.txt']=='//\nПривет'.encode(),data['live'].files['note1.txt']
    assert data['B'].files['note2.txt']=='//\nПривет'.encode(),data['B'].files['note2.txt']
    assert data['live'].files['note2.txt']==b'x'
    print('PASS editor: drag, cross-file clipboard, UTF-8 selection, undo, redo, new history branch')
