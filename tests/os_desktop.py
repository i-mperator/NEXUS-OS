"""Real PS/2 input into the graphical guest. No injected kernel state."""
import subprocess
import tempfile
import time
from pathlib import Path
from guest import Guest

def snap(name):
    time.sleep(.18)
    assert g.screenshot(f'build/os/{name}.png')==(1024,768)

with tempfile.TemporaryDirectory() as tmp:
    path=Path(tmp)/'home.img'
    subprocess.run(['python3','tools/mkhome.py',str(path)],check=True)
    with Guest(disk=path) as g:
        assert 'VIDEO 1024x768x32' in g.log and 'PS2 mouse=1' in g.log
        snap('desktop')
        g.move(107-512,706-384)
        g.click()
        for code in ('r','u','n','spc','f','i','b','spc','3','0','ret'):
            g.key(code)
        g.expect('fib = 832040')
        g.cmd("apps","fault  ELF64")
        snap('terminal')
        g.key('esc')
        g.key('f2')
        snap('files')
        g.key('f3')
        for code in ('shift+n','e','x','ret','ctrl+spc','shift+g','h','b','d','t','n','ctrl+s'):
            g.key(code)
        g.expect('HOME commit=2')
        g.cmd('ls','note1.txt')
        time.sleep(2.2)
        snap('note')
        g.key('esc')
        g.key('f4')
        g.key('t')
        g.expect('countdown 30')
        snap('monitor')
        g.key('esc')
        g.key('f6')
        g.key('right')
        snap('settings')
        g.key('esc')
        g.key('f5')
        g.expect(r'ECHO 120 11D28775',timeout=18)
        snap('echo')
        g.key('r')
        g.expect(r'ECHO 0 EF7D5307',timeout=18)
        g.cmd('off','POWER OFF')
        g.p.wait(timeout=4)
    assert 'Nex\nПривет'.encode() in path.read_bytes()
    print('PASS desktop: PS/2 mouse, keys, RU note, background, tasks and ECHO')
