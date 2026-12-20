"""Surface UTF-8 bytes and detect a multi-byte write across a page boundary."""
from pathlib import Path
import tempfile
from guest import Guest
from os_live import compare,free
from mkhome import volume

paint='fn paint(p:buf,x:u32,y:u32,t:u32)->u32 {return read(p,4056+x%40);}'
source=r'''
const LF:u32='\n';
fn letters(p:buf,i:u32)->u32 {
    return put(p,put(p,i,"Я // ☀"),"\t\"\\\0'");
}
fn update(p:buf,k:u32,t:u32)->u32 {
    let n:u32=letters(p,4056);
    write(p,n,LF+'A');
    n=put(p,n+1,"\x00\x7f\x80\xae\xFE\xffA\\xFFы");
    write(p,n,'\xC1');
    n=put(p,4094,"Я");
    n=put(p,n,"");
    return n-4096;
}
'''+paint

def at(i,text):
    return 'fn update(p:buf,k:u32,t:u32)->u32{return put(p,'+i+','+text+');}'+paint
bad=[
    ('fn x()->u32{return \'я\';}','one byte'),
    (at('1','"open'),'quoted literal'),
    (at('1',r'"\z"'),'unknown escape'),
    (at('1',r'"\x0"'),'expected two hex digits'),
    (at('1',r'"\xg1"'),'expected two hex digits'),
    (at('0','1'),'quoted literal'),
    (at('1','"'+('b'*4097)+'"'),'string exceeds buffer')
]
with tempfile.TemporaryDirectory() as tmp:
    path=Path(tmp)/'text.img'
    files={'abc.nex':source,'over.nex':at('4095','"Я"'),'wrap.nex':at('0-1','"X"')}
    files.update({f'e{i}.nex':s for i,(s,_) in enumerate(bad)})
    path.write_bytes(volume(files))
    with Guest(ram=16,disk=path) as g:
        base=free(g)
        g.move(-471,127)
        g.cmd('build abc.nex 1','STAGE first pid=2')
        g.key('p')
        compare(g,source)
        g.key('q')
        g.expect('KILL pid=2')
        assert free(g)==base
        for key in ['over','wrap']:
            g.cmd('build '+key+'.nex 1','fault 6 in '+key+'.elf')
            assert free(g)==base
        for i,(_,error) in enumerate(bad):
            g.cmd(f'build e{i}.nex',error)
            g.expect(r'EXIT pid=\d+ status=1')
            assert free(g)==base
        print('PASS NEX text: UTF-8, nested writes, escapes, exact end, oversized and invalid literals')
