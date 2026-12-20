"""A sleeping scene must still receive releases, gestures and changes of role."""
from pathlib import Path
import struct
import tempfile
import time
import zlib
from guest import Guest
from os_live import free
from mkhome import volume

source = '''
fn draw(p:buf,k:u32,t:u32,a:u32,h:u32)->u32 {
    write32(p,0,k);
    write32(p,4,h);
    write32(p,8,t);
    if k!=16 && !wait_input() {return 1;}
    return 0;
}'''


def key(code, down):
    g.call('input-send-event', events=[
        dict(type='key', data=dict(key=dict(type='qcode', data=code), down=down))])


def still(count, events=0, held=0, mode='visible'):
    pixels = struct.pack('<III',events,held,count-1).ljust(15360, b'\0')
    expected = (count,mode,zlib.crc32(pixels))
    def sample():
        row = g.cmd('scene', r'canvas pid=2 frames=(\d+) (\w+) crc=([0-9A-F]{8})')
        return int(row[1]), row[2], int(row[3],16)
    # Focus can already be visible between the wait_input and present
    # syscalls. Synchronize on the actual frame before measuring stillness.
    deadline = time.monotonic()+1
    while True:
        observed=sample()
        if observed==expected: break
        assert observed[0]<=count and time.monotonic()<deadline, (observed, expected, g.log[-470:])
        time.sleep(.02)
    for delay in (.05,.10):
        time.sleep(delay)
        observed=sample()
        assert observed == expected, (observed, expected, g.log[-470:])


def footer():
    time.sleep(.15)
    shot = Path(g.temp.name, 'footer.ppm')
    g.call('screendump', filename=str(shot))
    rgb = shot.read_bytes().split(b'\n',3)[-1]
    return b''.join(rgb[3*(1024*y+189):3*(1024*y+686)] for y in range(576,604))


with tempfile.TemporaryDirectory() as tmp:
    path = Path(tmp)/'sleep.img'
    path.write_bytes(volume({'line.nex':source,
        'plain.nex':'fn f(n:u32)->u32 {if wait_input(){return 0;}return n;}',
        'named.nex':'fn wait_input(n:u32)->u32{return n+91;} fn f(n:u32)->u32{return wait_input(n);}',
        'bad.nex':'fn f()->bool{return wait_input(1);}'}))
    with Guest(ram=16,disk=path) as g:
        base=free(g)
        g.cmd('build line.nex 1','STAGE first pid=2')
        still(1)
        key('w',True)
        still(2,4,4)
        key('w',False)
        still(3)
        g.key('spc')
        still(5)   # omitted the request on frame four
        key('right',True)
        still(6,2,2)
        g.key('f1')
        key('right',False)
        still(6,2,2,'hidden')
        g.key('ctrl+f12')
        still(7)
        g.key('b')
        still(8,1<<24,0,'background')
        g.key('ctrl+f12')
        still(9)
        g.key('p')
        g.move(229-512,218-384)
        g.button(True)
        g.move(128,96)
        g.button(False)
        still(9,mode='paused')
        g.key('p')
        still(11,0x80000080+(42<<8)+(34<<16))
        g.key('q')
        g.expect('KILL pid=2')
        assert free(g)==base
        g.cmd('build plain.nex 182','result = 182')
        g.cmd('build named.nex 23','result = 114')
        g.cmd('build bad.nex','expected closing parenthesis')
        g.expect(r'EXIT pid=\d+ status=1')
        assert free(g)==base
    path.write_bytes(volume({'line.nex':source}))
    with Guest(ram=16,disk=path) as g:
        base=free(g)
        for k in ('f2','ret','ctrl+r'):
            g.key(k)
        g.expect('SKETCH ready=2')
        still(1,mode='preview')
        g.move(678+170-512,189+354-384)
        g.click()
        still(2,32,mode='preview')
        g.move(80,0)
        g.click()
        still(2,32)
        g.key('r')
        still(3,64)
        g.key('q')
        g.expect('KILL pid=2')
        assert free(g)==base
    with Guest(ram=16,disk=path,wav=Path(tmp)/'mute.wav') as g:
        base=free(g)
        g.cmd('demo glass','STAGE first pid=2')
        g.move(189+110*4-512,178+8*4-384)
        text=footer()
        g.move(0,40*4)
        assert footer()!=text
        g.cmd('scene','canvas pid=2 frames=1 visible')
        g.key('spc')
        time.sleep(.25)
        assert int(g.cmd('scene',r'canvas pid=2 frames=(\d+) visible')[1])>3
        g.key('spc')
        time.sleep(.12)
        count=g.cmd('scene',r'canvas pid=2 frames=(\d+) visible')[1]
        time.sleep(.3)
        g.cmd('scene',f'canvas pid=2 frames={count} visible')
        g.cmd('kill 2','KILL pid=2')
        assert free(g)==base
print('PASS wait_input: idle, key release, hidden focus, wallpaper, drag, preview, hover and music')
