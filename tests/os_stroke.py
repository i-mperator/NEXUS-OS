"""A fast brush stroke keeps its start while a paused program cannot consume input."""
import struct
import tempfile
import time
from pathlib import Path
import zlib
from guest import Guest
from os_live import free
from mkhome import volume

source='''
fn draw(p:buf,k:u32,t:u32,s:u32,h:u32)->u32 {
    if k!=0 || h!=0 {
        let n:u32=read32(p,16384);
        write32(p,n,k);
        write32(p,n+4,h);
        write32(p,16384,n+8);
    }
    return 0;
}'''
def expect(g,*events):
    data=b''.join(struct.pack('<II',e,0) for e in events).ljust(15360,b'\0')
    target=zlib.crc32(data)
    for _ in range(24):
        time.sleep(.052)
        screen=g.cmd('scene',r'canvas pid=2 frames=\d+ visible crc=([0-9A-F]{8})')
        if int(screen[1],16)==target: return
    raise AssertionError((hex(target),screen[0],g.log[-500:]))

with tempfile.TemporaryDirectory() as tmp:
    path=Path(tmp)/'strokes.img'
    path.write_bytes(volume({'line.nex':source}))
    with Guest(ram=16,disk=path) as g:
        base=free(g)
        g.cmd('build line.nex 1','STAGE first pid=2')
        g.key('p')
        g.expect('PAUSE pid=2')
        g.move(229-512,218-384)
        g.button(True)
        g.move(128,96)
        g.button(False)
        g.key('p')
        g.expect('RESUME pid=2')
        events=[128+(10<<8)+(10<<16),0x80000080+(42<<8)+(34<<16)]
        expect(g,*events)
        for key,bits in [('ctrl+z',1<<29),('ctrl+d',1<<30),('ctrl+y',1<<29)]:
            g.key(key)
            events.append(bits)
            expect(g,*events)
        g.key('q')
        g.expect('KILL pid=2')
        assert free(g)==base
print('PASS brush strokes: queued press, final drag, undo and duplicate without held movement')
