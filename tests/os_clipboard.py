"""Shared UI clipboard. No control bytes may execute terminal input."""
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
    path=Path(tmp)/'clipboard.img'
    path.write_bytes(volume({'one':'echo hello','many':'echo bad\necho also-bad',
                             'long':'t'*121,'phrase':'Море','words':'Свет и Море','name':'copy.txt'}))
    with Guest(disk=path,ram=16) as g:
        # Insertion into a line is editable on both sides. Copy it before
        # running to verify where the cursor was after the paste.
        keys('f2 ret ctrl+a ctrl+c f1 x home ctrl+v minus ctrl+shift+c ret')
        g.expect('hello-x\nnx> ')
        keys('f3 ctrl+n ctrl+v ctrl+s')
        g.expect('HOME commit=2')
        # Reject the entire paste when it cannot fit, has multiple lines
        # or is not representable in the ASCII terminal.
        for _ in range(3):
            keys('f2 down ret ctrl+a ctrl+c f1 e c h o spc ctrl+shift+v o k ret')
            g.expect('ok\nnx> ')
        assert 'bad' not in g.log
        # Reuse the UTF-8 selection in Find, cut it, paste in a new note.
        keys('f2 down ret ctrl+f ctrl+a ctrl+v ctrl+a ctrl+x esc ctrl+n ctrl+v ctrl+s')
        g.expect('HOME commit=3')
        # A filename can also be taken from another document.
        keys('f2 down ret ctrl+a ctrl+c ctrl+shift+s ctrl+v ret')
        g.expect('HOME commit=4')
        g.cmd('off','POWER OFF')
        assert g.p.wait(timeout=4)==0
    data=versions(path)['live'].files
    assert data['note1.txt']==b'echo hello-x'
    assert data['note2.txt']=='Море'.encode()
    assert data['copy.txt']==b'copy.txt'
    print('PASS clipboard: terminal edit, rejected multiline/overflow, UTF-8 fields and Save As')
