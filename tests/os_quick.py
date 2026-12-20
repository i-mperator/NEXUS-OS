"""PS/2 launcher, checked Home activation and the in-palette NEX calculator."""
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

def calculated(n):
    pid=g.expect(r'FILTER done=(\d+) bytes='+str(n)+r'\n')[1]
    g.expect('EXIT pid='+pid+' status=0')
    time.sleep(.09)
    assert free(g)==base

def shut():
    g.cmd('off','POWER OFF')
    assert g.p.wait(timeout=4)==0

def capture(name):
    time.sleep(.2)
    assert g.screenshot('build/os/'+name+'.png')==(1024,768)

with tempfile.TemporaryDirectory() as tmp:
    path=Path(tmp)/'quick.img'
    formula='0xff + 3 * (8 - 2)'
    path.write_bytes(volume({'formula.txt':formula,'code.nex':'fn x(n:u32)->u32{return n+13;}'}))
    with Guest(ram=16,disk=path,wav=Path(tmp)/'quiet.wav',rtc='2026-12-20T21:16:00') as g:
        base=free(g)
        mouse=(512,384)
        click(326,15)
        capture('quick')
        keys('f9')
        g.cmd('music now',' paused')
        keys('f9 f10 f11')
        g.cmd('music now',' playing')
        keys('f o r m ret ctrl+a ctrl+shift+k')
        calculated(3)
        capture('qselection')
        keys('ctrl+ret ctrl+s')
        g.expect('HOME commit=2')
        g.cmd('cat formula.txt','273')
        keys('ctrl+z ctrl+s')
        g.expect('HOME commit=3')
        g.cmd('cat formula.txt','0xff')
        keys('ctrl+y ctrl+s')
        g.expect('HOME commit=4')
        # Submit immediately after typing. Only the matching result may
        # complete pending copy. Editing or closing cancels pending intent.
        keys('shift+esc equal 5 ret')
        calculated(1)
        keys('f3 ctrl+n ctrl+v spc ctrl+k equal 0')
        calculated(1)
        click(235,335)  # high bit of 0
        calculated(11)
        keys('shift+ret ctrl+v spc alt+spc equal up')
        calculated(11)
        click(726,306)  # copy binary
        keys('ctrl+v spc ctrl+k equal 1 slash 0 ret')
        calculated(len('Деление на ноль'.encode()))
        keys('esc ctrl+v spc ctrl+k equal 9 shift+equal 1 tab')
        calculated(2)
        keys('shift+8 5 ret')
        calculated(2)
        keys('ctrl+v ctrl+s')
        g.expect('HOME commit=5')
        result='5 0x80000000 '+'0b1'+'0'*31+' '
        result+=result.split()[2]+' 50'
        g.cmd('cat note1.txt',result)
        # The program list works in both layouts. Do not lose the old note.
        keys('ctrl+k ctrl+spc v f z r b ctrl+ret ctrl+spc ctrl+s')
        g.expect('HOME commit=6')
        keys('ctrl+k p o l a r ret')
        g.expect('TRACK polar bpm=76')
        keys('ctrl+k a l b u m ret')
        g.expect('ALBUM on')
        keys('ctrl+k b e a ret')
        pid=g.expect(r'STAGE first pid=(\d+)\n')[1]
        keys('ctrl+k')
        # A frame already executing at the time of the key press may
        # complete. Observe N_PRESENT's wait before checking for wakes.
        first=int(g.cmd('scene',r'frames=(\d+) hidden')[1])
        for attempt in range(20):
            state=g.cmd('ps',rf'#{pid} beacons\.nex  (\w+)  ')[1]
            if state=='window': break
            time.sleep(.025)
        assert state=='window',g.log[-1250:]
        frame=int(g.cmd('scene',r'frames=(\d+) hidden')[1])
        assert first<=frame<=first+1,g.log[-800:]
        keys('w a s d down up')
        assert int(g.cmd('scene',r'frames=(\d+) hidden')[1])==frame,g.log[-700:]
        keys('esc q')
        g.expect('KILL pid='+pid)
        assert free(g)==base
        # Enter on a Home ELF only reveals. A changed selection cannot
        # launch anything until it has been inspected and chosen again.
        g.cmd('build code.nex','built code.elf')
        g.expect(r'EXIT pid=\d+ status=0')
        start=g.pos
        keys('ctrl+k c o d e dot e l f ret')
        g.cmd('ps','0 active')
        keys('ctrl+k c o d e dot e l f')
        g.cmd('mv code.elf moved.elf','saved revision')
        keys('ctrl+ret esc')
        g.cmd('ps','0 active')
        assert 'EXEC pid=' not in g.log[start:g.pos]
        keys('ctrl+k m o v e d dot e l f ctrl+ret')
        g.expect(r'result = 23\n')
        g.expect(r'EXIT pid=\d+ status=0')
        assert free(g)==base
        g.cmd('music','underruns 0')
        shut()
    data=versions(path)['live'].files
    assert data['formula.txt']==b'273'
    assert data['note1.txt']==result.encode(),data['note1.txt']
    assert data['beacons.nex']==Path('examples/beacons.nex').read_bytes()
    print('PASS quick: search in two languages, music, stage focus, ELF identity, bits, history and undo')
