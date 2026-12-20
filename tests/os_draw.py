"""Compare retained direct frames and overlapping byte moves on native NEXC."""
from pathlib import Path
import tempfile
import time
from guest import Guest
from os_live import free,compare
from mkhome import volume
from home import versions

source="""
const W:u32=160;
const S:u32=16384;
fn draw(p:buf,k:u32,t:u32,seed:u32,held:u32,music:u32)->u32 {
    if (k&32)!=0 {return 1;}
    if t==0 {fill(p,0,20480,seed);}
    if (k&16)!=0 {write(p,20479,85);}
    write32(p,S,read32(p,S)*13+37);
    copy(p,W,p,0,W*95);
    for x in 0..W {
        write(p,x,read(p,20479)+x*3+t+held+music);
    }
    write32(p,33,read32(p,S));
    fill(p,10,7,put(p,1,"ABC")+t);
    fill(p,20480,0,0);
    copy(p,0,p,20480,0);
    return 0;
}"""
def shut(g):
    g.cmd('off','POWER OFF')
    assert g.p.wait(timeout=4)==0

def bad(body):
    return 'fn draw(p:buf,k:u32,t:u32)->u32{'+body+';return 0;}'

with tempfile.TemporaryDirectory() as tmp:
    path=Path(tmp)/'draw.img'
    errors=['fill(p,20480,1,1)','fill(p,20481,0,1)','fill(p,4,0xffffffff,0)',
            'copy(p,20477,p,0,4)','copy(p,0,p,20477,4)','copy(p,0-1,p,0,0)',
            'copy(p,0,p,0-1,4)','copy(p,0,p,0,0xffffffff)','write32(p,20477,1)']
    files={f'f{i}.nex':bad(body) for i,body in enumerate(errors)}
    files['bad.nex']='fn draw(p:buf,k:u32)->u32{return 0;}'
    files['draw.nex']=source
    path.write_bytes(volume(files))
    with Guest(ram=16,disk=path) as g:
        base=free(g)
        g.move(-471,127)
        g.cmd('build draw.nex 122','STAGE first pid=2')
        time.sleep(.3)
        g.key('p')
        first=compare(g,source,122)
        g.key('spc')
        g.key('p')
        time.sleep(.25)
        g.key('p')
        last=compare(g,source,122,first,16)
        g.key('ret')
        g.key('p')
        g.expect('EXIT pid=2 status=0')
        assert free(g)==base
        g.cmd('build bad.nex','expected draw')
        g.expect(r'EXIT pid=\d+ status=1')
        for i in range(len(errors)):
            g.build_to_fault(f'f{i}.nex',0,f'fault 6 in f{i}.elf')
            assert free(g)==base
        shut(g)
    with Guest(ram=16,disk=path,vga='none') as g:
        g.cmd('run draw.elf','scene requires a graphical desktop')
        g.expect('EXIT pid=1 status=1')
        shut(g)

    data=bytes((i*31+17)&255 for i in range(8192))
    files={'ranges.nex':Path('build/sdk/fixtures/ranges.nex').read_bytes(),'raw':data}
    path.write_bytes(volume(files))
    with Guest(ram=16,disk=path,vga='none') as g:
        base=free(g)
        g.cmd('filter ranges.nex raw output',r'FILTER done=\d+ bytes=8192')
        g.expect(r'EXIT pid=\d+ status=0')
        assert free(g)==base
        shut(g)
    out=bytearray(data)
    for i in range(512):
        j=i*3571%7000
        k=j+i*113%415
        size=i*4177%749
        if i%3==0: out[j:j+size]=bytes([(i*853+3)&255])*size
        elif i%3==1: out[k:k+size]=out[j:j+size]
        else: out[j:j+size]=out[k:k+size]
    out[:7]=bytes([123,65,6,6,6,6,6])
    saved=versions(path)['live'].files
    assert saved['raw']==data and saved['output']==out
    print('PASS draw: complete retained RGB frames',first,last,'bounds, input, 512 range ops and headless exit')
