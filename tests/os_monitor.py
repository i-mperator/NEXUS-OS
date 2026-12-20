"""Use the monitor against an actively running process, then a full table."""
import sys
import time
import tempfile
from pathlib import Path
from guest import Guest
sys.path.insert(0,'tools')
from mkhome import volume

def free(g):
    return int(g.cmd('mem',r'free (\d+) /')[1])

def slices(g,pid):
    return int(g.cmd('ps',rf'#{pid} spin.elf  paused  \d+ KiB  (\d+) slices')[1])

def profile(g,pid):
    detail=g.cmd(f'ps {pid}',rf'task {pid}  calls=(\d+) preempt=(\d+) frames=(\d+) tsc=(\d+)\n')
    return tuple(map(int,detail.groups()))

with tempfile.TemporaryDirectory() as tmp:
    path=Path(tmp)/'monitor.img'
    path.write_bytes(volume({'spin.nex':'fn work()->u32 {while true {}return 0;}'}))
    with Guest(disk=path,ram=16) as g:
        baseline=free(g)
        g.cmd('build spin.nex 1','EXEC pid=2 name=spin.elf')
        g.cmd('run ticker 60','started #3 ')
        g.cmd('run flock','STAGE first pid=4')
        g.key('f4')
        g.move(-471,127)
        time.sleep(1.46)
        g.key('p')
        g.expect('PAUSE pid=2\n')
        g.cmd('ps bad','usage: ps')
        g.cmd('ps 999','no such task')
        stopped=profile(g,2)
        assert stopped[0]==0 and stopped[1]>0 and stopped[2]==0 and stopped[3]>0
        n=slices(g,2)
        time.sleep(.28)
        assert slices(g,2)==n and n>5 and profile(g,2)==stopped
        g.cmd('resume 2','resumed #2')
        time.sleep(.82)
        g.screenshot('build/os/monitor.png')
        g.cmd('pause 2','paused #2')
        assert slices(g,2)>n and profile(g,2)[3]>stopped[3]
        g.key('end')
        g.key('ret')
        g.expect('STAGE focus pid=4')
        g.cmd('scene','frames=\\d+ visible')
        g.key('f4')
        for pid in range(5,18): g.cmd('run ticker 60',f'started #{pid} ')
        g.key('end')
        g.key('p')
        g.expect('PAUSE pid=17\n')
        g.screenshot('build/os/monitor-page.png')
        # Pending confirmation for a finished PID cannot be reused for a new
        # task that happens to be allocated in the same slot.
        g.key('delete')
        g.cmd('kill 17','stopped #17')
        g.cmd('run ticker 60','started #18 ')
        g.key('end')
        g.key('delete')
        g.cmd('ps','16 active')
        g.key('delete')
        g.expect('KILL pid=18\n')
        g.key('home')
        # First row stop button. The first click is a prompt, not a kill.
        g.move(825-41,267-511)
        g.click()
        g.cmd('ps','15 active')
        g.click()
        g.expect('KILL pid=2\n')
        for pid in range(3,17): g.cmd(f'kill {pid}',f'stopped #{pid}')
        g.cmd('pause 0','no such task')
        assert free(g)==baseline
        print('PASS monitor: live slices, pause, 16 PIDs, scene focus, stale confirmations, mouse stop and reclamation')
