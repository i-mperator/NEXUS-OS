"""Drive separate PS/2 down and up events through a real NEX scene."""
from pathlib import Path
import tempfile
import time
import zlib
from guest import Guest
from os_live import free
from mkhome import volume

source='''
fn update(p:buf,k:u32,t:u32,seed:u32,held:u32)->u32 {
    write(p,0,held+seed);
    return 0;
}
fn paint(p:buf,x:u32,y:u32,t:u32)->u32 {return read(p,0);}
'''
def key(g,code,down):
    g.call('input-send-event',events=[
        dict(type='key',data=dict(key=dict(type='qcode',data=code),down=down))])

def check(g,pid,mask):
    expected=zlib.crc32(bytes([mask+81])*(160*96))
    end=time.monotonic()+3
    passed=0
    while time.monotonic()<end:
        time.sleep(.07)
        report=g.cmd('scene',rf'canvas pid={pid} frames=(\d+) visible crc=([0-9A-F]{{8}})')
        if int(report[2],16)==expected:
            if passed and int(report[1])>passed: return
            passed=int(report[1])
    raise AssertionError((mask,report[2],hex(expected)))

with tempfile.TemporaryDirectory() as tmp:
    path=Path(tmp)/'input.img'
    path.write_bytes(volume({'keys.nex':source}))
    with Guest(ram=16,disk=path) as g:
        base=free(g)
        g.cmd('build keys.nex 81','STAGE first pid=2')
        check(g,2,0)
        key(g,'w',True)
        check(g,2,4)
        key(g,'right',True)
        check(g,2,6)
        key(g,'up',True)
        key(g,'w',False)
        check(g,2,6)
        key(g,'up',False)
        check(g,2,2)
        g.key('f3')
        g.key('ctrl+f12')
        check(g,2,0)
        key(g,'right',False)
        key(g,'a',True)
        check(g,2,1)
        g.cmd('run keys.elf 81','STAGE first pid=3')
        check(g,3,0)
        key(g,'a',False)
        key(g,'down',True)
        check(g,3,8)
        g.key('tab')
        check(g,2,0)
        key(g,'down',False)
        g.key('q')
        g.expect('KILL pid=2')
        g.key('q')
        g.expect('KILL pid=3')
        assert free(g)==base
        print('PASS held keys: directions, chords, aliases, releases, focus and PID isolation')
