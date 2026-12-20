"""Use the graphical filter workshop by mouse, from Files and from Notes."""
from pathlib import Path
import tempfile
import time
from guest import Guest
from os_live import free
from mkhome import volume
from home import versions

def keys(seq):
    for k in seq.split():
        g.key(k)

def click(x,y):
    global mouse
    g.move(x-mouse[0],y-mouse[1])
    g.click()
    mouse=x,y

def shut():
    g.cmd('off','POWER OFF')
    assert g.p.wait(timeout=4)==0

def output(n):
    pid=g.expect(r'FILTER done=(\d+) bytes='+str(n)+r'\n')[1]
    g.expect('EXIT pid='+pid+' status=0')
    assert free(g)==base

def name(s):
    keys('ctrl+a')
    for ch in s:
        g.key(ch if ch!='.' else 'dot')
    g.key('ret')

story='Тихая ночь.\n\nТри огня на горизонте.\nКаждый горит в своём ритме.\n'
code='fn filter(p:buf,n:u32,q:buf,a:u32)->u32 {write(q,0,a);return put(q,1," + Я");}'
spin='fn filter(p:buf,n:u32,q:buf)->u32 {while true {}return 0;}'
with tempfile.TemporaryDirectory() as tmp:
    path=Path(tmp)/'text.img'
    path.write_bytes(volume({'night.txt':story,'label.nex':code,'spin.nex':spin,
                             'empty':'','bits':b'\0\x80\xff'*2730+b'\xf1\xa0'}))
    with Guest(ram=16,disk=path,wav=Path(tmp)/'quiet.wav') as g:
        base=free(g)
        mouse=(512,384)
        g.key('f12')
        # The window is at (150,87), the client origin at (152,128).
        click(790,156)
        click(290,303)
        click(379,539)
        output(len(story.encode()))
        g.move(-320,-170)
        time.sleep(.2)
        g.screenshot('build/os/workshop.png')
        keys('spc spc s')
        name('night.txt')
        g.cmd('ls','revision 1')
        name('caps.txt')
        g.expect('HOME commit=2')
        keys('e ctrl+s')
        g.expect('HOME commit=3')
        # A filter edited in the notebook can target the same original document.
        keys('ctrl+shift+ret ret')
        output(len(story.encode()))
        keys('s ret')
        g.expect('HOME commit=4')
        keys('esc f2 t end 6 6 backspace 5 ret')
        output(6)
        keys('s ret')
        g.expect('HOME commit=5')
        # Choosing the next source and closing a hung job reclaims every page.
        keys('bracket_right ret')
        pid=g.filter_pid('spin.nex')
        keys('tab')
        g.expect('KILL pid='+pid)
        keys('esc')
        assert free(g)==base
        # A source that changes after selection must be reviewed before running.
        keys('f2 t end')
        g.cmd('write label.nex '+spin,'saved revision 6')
        keys('ret')
        assert free(g)==base
        keys('ret')
        pid=g.filter_pid('label.nex')
        keys('esc')
        g.expect('KILL pid='+pid)
        assert free(g)==base
        # Malformed UTF-8 at the end of a full last page cannot escape the view.
        keys('f2 down down down down t down down pgdn pgup ret')
        output(8192)
        keys('pgdn s ret')
        g.expect('HOME commit=7')
        keys('left ret')
        output(0)
        keys('s ret')
        g.expect('HOME commit=8')
        shut()
    files=versions(path)['live'].files
    assert files['night.txt']==story.encode()
    assert files['caps.txt']==files['result1.txt']==story.upper().encode()
    assert files['caps.nex']==Path('build/sdk/examples/caps.nex').read_bytes()
    assert files['result2.txt']=='A + Я'.encode()
    assert files['caps1.txt']==files['bits'] and files['caps2.txt']==b''
    assert not any(name.endswith('.elf') for name in files)
    print('PASS graphical filters: compare, source handoff, copy, stale program, cancel, empty and binary data')
