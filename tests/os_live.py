"""Cross-check interactive NEXC on the guest CPU and Wasm on the host."""
import re
import subprocess
import sys
import tempfile
import time
import zlib
from pathlib import Path
from guest import Guest
sys.path.insert(0,'tools')
from mkhome import volume

preview="""
import {readFileSync} from 'node:fs'
import {liveProgram} from './build/sdk/core/live.mjs'
const [seed,frames,when,keys]=process.argv.slice(1).map(Number)
const app=liveProgram(readFileSync(0,'utf8'),seed)
let pixels
for(let t=0;t<frames;t++) pixels=app.next(t===when?keys:0)
process.stdout.write(pixels)
"""
def compare(g, source, seed=0, when=-1, keys=0):
    time.sleep(.16)
    frame=g.cmd('scene',r'frames=(\d+) paused crc=([0-9A-F]{8})')
    n=int(frame[1])
    assert n>when and n>0
    wasm=subprocess.check_output(['node','--input-type=module','-e',preview,
                                str(seed),str(n),str(when),str(keys)],input=source.encode(),timeout=8)
    assert len(wasm)==160*96 and zlib.crc32(wasm)==int(frame[2],16), (n,frame[2],hex(zlib.crc32(wasm)))
    lut=bytes(map(int,re.findall(r'\d+',Path('build/palette.h').read_text().split('{')[1])))
    check_surface(g, wasm, lut, 'live')
    return n


def check_surface(guest, pixels, colors, name, *, settle=0):
    """Wait for one complete 4x RGB frame. A moving scene gets one snapshot."""
    assert len(pixels) == 160 * 96 and 3 * max(pixels) + 3 <= len(colors)
    rows = [b''.join(colors[i*3:i*3+3]*4 for i in pixels[a:a+160])
            for a in range(0, len(pixels), 160)]
    deadline = time.monotonic() + settle
    while True:
        assert guest.screenshot(f'build/os/{name}.png') == (1024, 768)
        rgb = Path(guest.temp.name, 'screen.ppm').read_bytes().split(b'\n', 3)[3]
        for y in range(4*len(rows)):
            start = ((178+y)*1024+189)*3
            row = rows[y//4]
            if row != rgb[start:start+len(row)]:
                break
        else:
            return
        assert time.monotonic() < deadline, (name, y//4, y%4)
        time.sleep(.05)


def free(g):
    return int(g.cmd('mem',r'free (\d+) /')[1])

source="""
fn ref(p:buf)->buf {return p;}
fn bump(p:buf,i:u32)->u32 {
    write(p,i,read(p,i)+11);
    return read(p,i);
}
fn update(b:buf,k:u32,t:u32,s:u32)->u32 {
    let p:buf=ref(b);
    write(p,4095,read(p,4095)+s+1);
    write(p,3,bump(p,0)*5+bump(p,0));
    if k!=0 {
        write(p,24,k);
        write(p,25,k>>8);
        write(p,26,k>>16);
    }
    if (k&32)!=0 {return 1;}
    return 0;
}
fn paint(p:buf,x:u32,y:u32,t:u32)->u32 {
    let a:u32=read(p,24)+read(p,25)*9+read(p,26)*17;
    return (x*5+y*x)^(read(p,4095)+read(p,3)+t+a);
}
"""
paint='fn paint(p:buf,x:u32,y:u32,t:u32)->u32{return 0;}'
def update(body):
    return 'fn update(p:buf,k:u32,t:u32)->u32{'+body+'}'+paint

def check():
    bad=[
       ('fn grow(p:buf)->u32{return 1;}','entry parameters must be u32'),
       (update('write(0,0,9);return 0;'),'expected buf'),
       (update('let n:u32=p;return n;'),'expected u32'),
       (update('let b:buf=p+1;return 0;'),'binary operands must be u32'),
       (paint,'expected update'),
       (update('return 0;').replace('x:u32','x:bool'),'expected paint'),
    ]
    files={f'e{i}.nex':s for i,(s,_) in enumerate(bad)}
    files.update({'app.nex':source,'load.nex':update('return read(p,4096);'),
                  'store.nex':update('write(p,0-1,12);return 0;')})
    with tempfile.TemporaryDirectory() as tmp:
        path=Path(tmp)/'home.img'
        path.write_bytes(volume(files))
        with Guest(ram=16,disk=path) as g:
            base=free(g)
            g.move(-471,127)
            g.cmd('build app.nex 4294967288','STAGE first pid=2')
            time.sleep(.27)
            g.key('p')
            first=compare(g,source,4294967288)
            # Pause queues the next event. Combine a click at (45,71) with two keys.
            g.move(189+45*4-41,178+71*4-511)
            g.click()
            g.move(-328,49)
            g.key('spc')
            g.key('left')
            g.key('p')
            time.sleep(.22)
            g.key('p')
            last=compare(g,source,4294967288,first,128+16+1+(45<<8)+(71<<16))
            g.key('ret')
            g.key('p')
            g.expect('EXIT pid=2 status=0')
            assert base==free(g),g.log[-1200:]
            for name in ['load','store']:
                g.build_to_fault(f'{name}.nex',0,f'fault 6 in {name}.elf')
                g.cmd('scene','no canvases')
                assert base==free(g),g.log[-1200:]
            for i,(_,error) in enumerate(bad):
                g.cmd(f'build e{i}.nex',error)
                g.expect(r'EXIT pid=\d+ status=1')
                assert base==free(g),g.log[-1200:]
            print(f'PASS interactive guest + Wasm: frames {first} and {last}, seed, events, full RGB, bounds and typing')
        with Guest(ram=16,disk=path,vga='none') as g:
            g.cmd('run app.elf','scene requires a graphical desktop')
            g.expect('EXIT pid=1 status=1')
            print('PASS headless live ELF')
if __name__=='__main__':
    check()
