"""Feed 819 unaligned, mixed-type records through the guest and Wasm compilers."""
from pathlib import Path
import random
import struct
import subprocess
import tempfile
from guest import Guest
from os_live import free
from mkhome import volume
from home import versions

layout='struct Point {tag:u8,x:i32,ok:bool,v:u32,}'
source=layout+'''
const N:u32=sizeof(Point);
const Flag:u32=offsetof(Point,ok);
fn point(a:buf,i:u32)->Point {return Point(a,i*N+2);}
fn step(a:Point,b:Point)->Point {
    b.tag=a.tag+261;
    b.x=-a.x;
    b.ok=!a.ok;
    b.v=a.v+1;
    return b;
}
fn filter(src:buf,n:u32,dst:buf)->u32 {
    write(dst,0,N);
    write(dst,1,Flag);
    for i in 0..(n-2)/N {
        let q:Point=point(dst,i);
        let r:Point=step(point(src,i),q);
        r.tag=q.tag+1;
        if r.ok && q.x<0 {q.v=~q.v;}
        if point(src,i).ok {q.x=q.x>>3;}
    }
    return n;
}
'''
wide='struct Wide{'+','.join(f'w{i}:u32' for i in range(128))+'}'
distant=wide+'''
fn filter(a:buf,n:u32,b:buf)->u32 {
    let q:Wide=Wide(b,8192-sizeof(Wide));
    q.w127=read32(a,1);
    q.w32=q.w127+5;
    write32(b,0,offsetof(Wide,w32));
    return 8192;
}
'''
def over(addr):
    return layout+'fn filter(a:buf,n:u32,b:buf)->u32{let p:Point=Point(a,'+addr+');return 0;}'

def bad(body):
    return layout+'struct Other{tag:u8,x:i32,ok:bool,v:u32} fn nope(a:Point,b:Other,p:buf)->u32{'+body+'return 1;}'

failures=[
    (bad('a=b;'),'expected matching record'),
    (bad('a.tag=a.x;'),'expected u32'),
    (bad('a.ok=1;'),'expected bool'),
    (bad('a.x=u32(1);'),'expected i32'),
    (bad('p=a;'),'expected buf'),
    (bad('a.b=0;'),'unknown field'),
    (bad('p.x=1;'),'expected record'),
    (bad('a.tag=sizeof(Dot);'),'unknown record'),
    (bad('let x:u8=0;'),'u8 only in fields'),
    (bad('a=Point(p,-1);'),'expected u32'),
    ('struct Bad{x:bool,x:i32}','duplicate field'),
    ('struct Bad{x:buf}','integer or bool field'),
    (layout+'const A:Point=0;','constants cannot hold records'),
    (layout+'fn Point()->u32{return 0;}','duplicate function'),
    (layout+'struct Point{x:u32}','duplicate or reserved record name'),
    (wide+'struct Overflow{one:u8}','128 fields'),
    (''.join('struct A'+str(i)+'{n:u32}' for i in range(17)),'16 records')
]
rnd=random.Random(7411)
points=struct.Struct('<BiBI')
data=bytearray(b'\x11\x55')
expected=bytearray([10,5])
for i in range(819):
    x=rnd.randrange(-2**31,2**31) if i else -2**31
    ok=rnd.randrange(256) if i%3 else 0
    tag=rnd.randrange(256)
    value=rnd.randrange(2**32) if i else 0xffffffff
    data.extend(points.pack(tag,x,ok,value))
    if x!=-2**31:
        x=-x
    value+=1
    if not ok and x<0:
        value=~value
    expected.extend(points.pack((tag+6)&255,x>>3 if ok else x,int(not ok),value&0xffffffff))
far=bytearray(8192)
word=int.from_bytes(data[1:5],'little')
struct.pack_into('<I',far,0,128)
struct.pack_into('<I',far,8192-512+128,(word+5)&0xffffffff)
struct.pack_into('<I',far,8192-4,word)
assert len(data)==len(expected)==8192

with tempfile.TemporaryDirectory() as tmp:
    path=Path(tmp)/'records.img'
    files={'points.nex':source,'wide.nex':distant,'input.bin':data,
           'over.nex':over('8183'),'wrap.nex':over('0xffffffff')}
    files.update({f'e{i}.nex':s for i,(s,_) in enumerate(failures)})
    path.write_bytes(volume(files))
    (Path(tmp)/'input.bin').write_bytes(data)
    for name,result in [('points',expected),('wide',far)]:
        src=Path(tmp)/(name+'.nex')
        src.write_text(files[src.name])
        assert subprocess.check_output(['./build/sdk/nexc',src,'--filter',Path(tmp)/'input.bin'],timeout=5)==result
    with Guest(ram=16,vga='none',disk=path) as g:
        base=free(g)
        for key in ['points','wide']:
            pid=g.cmd(f'filter {key}.nex input.bin {key}.bin',r'FILTER done=(\d+) bytes=8192')[1]
            g.expect('EXIT pid='+pid+' status=0')
            assert free(g)==base
        for key in ['over','wrap']:
            g.cmd('filter '+key+'.nex input.bin crash','fault 6 in '+key+'.nex')
            assert free(g)==base
        for i,(_,error) in enumerate(failures):
            g.cmd(f'build e{i}.nex',error)
            g.expect(r'EXIT pid=\d+ status=1')
            assert free(g)==base
        g.cmd('off','POWER OFF')
        assert g.p.wait(timeout=4)==0
    files=versions(path)['live'].files
    assert files['input.bin']==data and 'crash' not in files
    assert files['points.bin']==expected
    assert files['wide.bin']==far
print('PASS NEX records: 819 unaligned views, 128 fields, aliases, checks and compiler diagnostics')
