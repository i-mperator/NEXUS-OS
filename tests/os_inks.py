"""Compare two simultaneous color tables on Stage, the wallpaper and the editor."""
from pathlib import Path
import tempfile
import time
import re
from guest import Guest
from os_live import free
from mkhome import volume

source='''
fn draw(p:buf,k:u32,t:u32,n:u32)->u32 {
    if t==0 || (k&16)!=0 {
        for i in 0..16 {write32(p,20416+i*4,0xff121500+n+i*65536+(k&16));}
        if !inks(p,20416) {return 1;}
        fill(p,20416,64,0);
    }
    for j in 0..96 {
        for i in 0..20 {fill(p,j*160+i*8,8,i);}
    }
    return 0;
}
'''
palette=bytes(map(int,re.findall(r'\d+',Path('build/palette.h').read_text().split('{')[1])))

def color(i,n):
    if i>=16: return palette[3*i:3*i+3]
    return (0x121500+n+i*65536).to_bytes(3,'big')

def screen():
    time.sleep(.16)
    dest=Path(g.temp.name)/'ink.ppm'
    g.call('screendump',filename=str(dest))
    return dest.read_bytes().split(b'\n',3)[3]

def verify(n,scale=4):
    rgb=screen()
    left,top=(189,178) if scale==4 else (686,245)
    row=b''.join(color(i,n)*8*scale for i in range(20))
    for j in range(96*scale):
        start=((j+top)*1024+left)*3
        assert rgb[start:start+len(row)]==row,(n,scale,j)

with tempfile.TemporaryDirectory() as tmp:
    path=Path(tmp)/'colors.img'
    path.write_bytes(volume({'color.nex':source,'fault.nex':source.replace('inks(p,20416)','inks(p,20417)')}))
    with Guest(ram=16,disk=path) as g:
        base=free(g)
        g.move(-471,127)
        g.cmd('build color.nex 1','STAGE first pid=2')
        verify(1)
        g.key('spc')
        verify(17)
        g.cmd('run color.elf 2','STAGE first pid=3')
        verify(2)
        g.key('tab')
        verify(17)
        g.key('b')
        g.expect('WALL pid=2')
        rgb=screen()
        for i in range(2,9):
            start=(100*1024+(i-2)*64+2)*3
            assert rgb[start:start+3]==color(i,17),(i,rgb[start:start+3])
        g.key('ctrl+f12')
        verify(17)
        g.key('q')
        g.expect('KILL pid=2')
        verify(2)
        g.key('q')
        g.expect('KILL pid=3')
        assert free(g)==base
        g.build_to_fault('fault.nex',1,'fault 6 in fault.elf')
        assert free(g)==base
        for key in ['f2','ret','ctrl+r']: g.key(key)
        g.expect(r'SKETCH ready=\d+ type=3')
        verify(10,scale=2)
        g.key('ctrl+shift+r')
        g.expect('SKETCH closed')
        g.key('shift+esc')
        time.sleep(.2)
        assert free(g)==base,g.log[-680:]
print('PASS per-canvas colors: 16 slots, two live surfaces, palette snapshot, desktop, preview, bounds')
