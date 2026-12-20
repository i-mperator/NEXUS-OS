"""Exercise the CPL3 canvas lifecycle through real PS/2 input and serial status."""
import time
from guest import Guest


def free(g):
    return int(g.cmd("mem", r"free (\d+) /").group(1))


def frame(g, pid, state):
    match=g.cmd("scene", rf"canvas pid={pid} frames=(\d+) {state} crc=([0-9A-F]{{8}})")
    return int(match[1]),match[2]


def frozen(g, pid, state):
    # A user update already in flight can finish before the next N_PRESENT blocks.
    time.sleep(.15)
    a=frame(g,pid,state)
    time.sleep(.24)
    assert a==frame(g,pid,state)
    return a


with Guest(ram=16) as g:
    baseline=free(g)
    g.key('ctrl+f12')
    g.key('ret')
    g.expect('STAGE first pid=1')
    initial=frame(g,1,'visible')
    g.move(-471,127)
    time.sleep(.9)
    assert g.screenshot('build/os/flock.png')==(1024,768)
    g.key('p')
    still=frozen(g,1,'paused')
    assert still[0]>initial[0] and initial[1]!=still[1]
    g.move(516,-220)
    g.click()
    g.key('spc')
    g.key('p')
    time.sleep(.3)
    g.key('f1')
    hidden=frozen(g,1,'hidden')
    assert hidden[0]>still[0] and hidden[1]!=still[1]
    g.key('ctrl+f12')
    g.key('r')
    g.cmd('run flock 1','STAGE first pid=2')
    hidden=frozen(g,1,'hidden')
    frame(g,2,'visible')
    g.key('tab')
    g.expect('STAGE focus pid=1')
    frozen(g,2,'hidden')
    assert frame(g,1,'visible')[0]>hidden[0]
    g.key('q')
    g.expect('KILL pid=1')
    g.expect('STAGE focus pid=2')
    g.key('esc')
    frozen(g,2,'hidden')
    g.key('ctrl+f12')
    g.move(835-557,100-291)
    g.click()
    g.expect('KILL pid=2')
    g.cmd('scene','no canvases')
    assert free(g)==baseline
    g.cmd('run fault 2','surface bounds rejected')
    g.expect('fault 6 in fault #3')
    g.cmd('scene','no canvases')
    assert free(g)==baseline
    print('PASS stage: presentation, pause, hidden, tab, stop, fault and page reclamation')

with Guest(ram=16,vga='none') as g:
    baseline=free(g)
    g.cmd('run flock','flock requires graphics')
    g.expect('EXIT pid=1 status=1')
    assert free(g)==baseline
    print('PASS headless window refusal')
