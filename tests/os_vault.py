"""Use keyboard and pointer to capture, restore and delete Home snapshots."""
from pathlib import Path
import tempfile
import time
import subprocess
from guest import Guest

with tempfile.TemporaryDirectory() as tmp:
    path=Path(tmp)/'vault.img'
    subprocess.run(['python3','tools/mkhome.py',str(path)],check=True)
    with Guest(disk=path) as g:
        g.key('f7')
        for k in ('ret','a','l','p','h','a','ret'): g.key(k)
        g.expect('SNAP saved 1 at 1')
        g.cmd('write memo first','saved revision 2')
        g.cmd('build lens.nex','built lens.elf')
        g.cmd('snapshot orbit','snapshot 2 saved')
        g.cmd('write memo second','saved revision 4')
        g.cmd('build fib.nex','built fib.elf')
        g.cmd('snapshot fib','snapshot 3 saved')
        g.key('down')
        g.move(-432,210)
        time.sleep(2.4)
        g.screenshot('build/os/vault.png')
        g.key('ret')
        # Pending confirmation cannot authorize changes to a newer folder.
        g.cmd('write memo third','saved revision 6')
        g.key('y')
        g.cmd('cat memo','third')
        g.key('ret')
        g.key('y')
        g.expect('HOME commit=7')
        g.cmd('cat memo','first')
        g.cmd('run fib.elf 10','unknown program')
        g.key('f2')
        g.key('u')
        g.expect('HOME commit=8')
        g.cmd('cat memo','third')
        g.cmd('run fib.elf 10','result = 55')
        g.key('f3')
        g.key('x')
        g.key('f7')
        g.key('ret')
        g.key('y')
        g.cmd('cat memo','third')
        # Click Delete and then Yes at the bottom of the window.
        g.move(580-80,553-594)
        g.click()
        g.move(160,0)
        g.click()
        g.expect('SNAP removed 2')
        g.cmd('snapshots','2  empty')
        print('PASS vault: keys, mouse, stale confirmation, unsaved edits, restore and undo')
