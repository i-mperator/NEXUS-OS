"""A guest can propose bytes but only a user action can publish a document."""
from pathlib import Path
import tempfile
import time
from guest import Guest
from os_live import free
from mkhome import volume
from home import versions

source='''
fn color(x:bool)->u32 {if x {return 100;}return 50;}
fn draw(p:buf,k:u32,t:u32)->u32 {
    if t==0 || (k&16)!=0 {
        let v:u32=read(p,0)+1;
        fill(p,16384,4096,v);
        write32(p,20476,0xfffffe0a);
        fill(p,1,15359,color(offer(p,16384,4096)));
        write(p,0,v);
        fill(p,16384,4096,0);
        if read(p,15359)!=100 || offer(p,0,4097) || offer(p,20480,0) {return 1;}
    }
    return 0;
}
'''
tail=bytes([10,254,255,255])

def keys(s):
    for k in s.split(): g.key(k)

def shut():
    g.cmd('off','POWER OFF')
    assert g.p.wait(timeout=4)==0

with tempfile.TemporaryDirectory() as tmp:
    path=Path(tmp)/'offers.img'
    files={
        'doc.nex':source,'export1.bin':'keep',
        'over.nex':source.replace('offer(p,16384,4096)','offer(p,16385,4096)'),
        'wrap.nex':source.replace('offer(p,16384,4096)','offer(p,0xffffffff,1)'),
        'stop.nex':'fn filter(p:buf,n:u32,b:buf)->u32 {if offer(p,0,n){return 1;}return 0;}'
    }
    path.write_bytes(volume(files))
    with Guest(ram=16,disk=path) as g:
        base=free(g)
        g.cmd('build doc.nex 1','STAGE first pid=2')
        g.cmd('ls','revision 2')
        keys('ctrl+s')
        g.expect('OFFER saved=export2.bin pid=2 bytes=4096')
        keys('spc')
        time.sleep(.15)
        g.cmd('write export2.bin other','saved revision 4')
        keys('ctrl+s')
        time.sleep(.12)
        g.cmd('ls','revision 4')
        # A conflicting target cannot be written even through Save As.
        keys('ctrl+shift+s e x p o r t 1 dot b i n ret')
        g.cmd('ls','revision 4')
        keys('ctrl+a a dot b i n ret')
        g.expect('OFFER saved=a.bin pid=2 bytes=4096')
        keys('spc')
        time.sleep(.18)
        keys('ctrl+s')
        g.expect('OFFER saved=a.bin pid=2 bytes=4096')
        # Keep a byte-identical copy under a second name for the host to verify.
        keys('ctrl+shift+s b dot b i n ret')
        g.expect('OFFER saved=b.bin pid=2 bytes=4096')
        keys('spc')
        time.sleep(.17)
        keys('q')
        g.cmd('scene','canvas pid=2')
        keys('q')
        g.expect('KILL pid=2')
        assert free(g)==base
        # The same slot must not retain data or the earlier save dialog.
        g.cmd('run doc.elf','STAGE first pid=3')
        keys('ctrl+shift+s')
        g.cmd('kill 3','stopped #3')
        assert free(g)==base
        g.cmd('run doc.elf','STAGE first pid=4')
        keys('ctrl+s')
        g.expect('OFFER saved=export3.bin pid=4 bytes=4096')
        keys('q')
        g.expect('KILL pid=4')
        for stem in ['over','wrap']:
            g.build_to_fault(stem+'.nex',1,'fault 6 in '+stem+'.elf')
            assert free(g)==base
        g.cmd('filter stop.nex export1.bin','FILTER done=\\d+ bytes=0')
        g.expect(r'EXIT pid=\d+ status=0')
        assert free(g)==base
        shut()
    out=versions(path)['live'].files
    assert out['export1.bin']==b'keep' and out['export2.bin']==b'other'
    assert out['a.bin']==out['b.bin']==bytes([3])*4092+tail
    assert out['export3.bin']==bytes([1])*4092+tail
    assert set(name for name in out if name.endswith('.bin'))=={'a.bin','b.bin','export1.bin','export2.bin','export3.bin'}
    path.write_bytes(volume({'doc.elf':out['doc.elf'],**{str(i):'x' for i in range(31)}}))
    with Guest(ram=16,disk=path) as g:
        base=free(g)
        g.cmd('run doc.elf','STAGE first pid=1')
        keys('spc')
        time.sleep(.14)
        keys('ctrl+s q')
        g.cmd('scene','canvas pid=1')
        g.cmd('ls','revision 1')
        g.cmd('rm 0','saved revision 2')
        keys('ctrl+s')
        g.expect('OFFER saved=export1.bin pid=1 bytes=4096')
        keys('q')
        g.expect('KILL pid=1')
        assert free(g)==base
        shut()
    assert versions(path)['live'].files['export1.bin']==bytes([2])*4092+tail
print('PASS user document offers: exact 4 KiB, explicit save, conflicts, copies, close, kill, full disk, traps')
