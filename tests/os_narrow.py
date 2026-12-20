"""Cross-check all possible halfwords in one guest filter and an independent Python oracle."""
from pathlib import Path
import struct
import subprocess
import tempfile
from guest import Guest
from os_live import free
from mkhome import volume
from home import versions

source='''
struct Sample {hi:i8, left:i16, right:u16}
fn check(p:buf,x:u32)->u32 {
    let v:Sample=Sample(p,8186);
    v.hi=i32(x);
    v.left=i32(x);
    v.right=x;
    write16(p,8183,x);
    return u32(v.hi*19+v.left*31)^(v.right*16381+read16(p,8183));
}
fn filter(src:buf,n:u32,dst:buf)->u32 {
    fill(dst,0,8192,197);
    for page in 0..256 {
        let hash:u32=0;
        for i in 0..256 {
            hash=hash*16777619^check(dst,0xbeef0000+page*256+i);
        }
        write32(dst,page*4,hash);
    }
    write16(dst,8190,read16(src,0)+65535);
    return 8192;
}'''
def bad(line):
    return 'fn filter(a:buf,n:u32,b:buf)->u32{'+line+'return 1;}'

result=bytearray([197])*8192
for page in range(256):
    h=0
    for i in range(256):
        x=page*256+i
        s=x-65536 if x>=32768 else x
        b=i-256 if i>=128 else i
        h=((h*16777619)^(b*19+s*31)^(x*16381+x))&0xffffffff
    struct.pack_into('<I',result,page*4,h)
result[8183:]=bytes.fromhex('ff ff c5 ff ff ff ff 33 12')
invalid=[
    ('struct R{x:u16}fn f(p:buf)->u32{let v:R=R(p,1);v.x=-1;return 0;}','expected u32'),
    ('struct R{x:i8}fn f(p:buf)->u32{let v:R=R(p,1);v.x=read16(p,0);return 0;}','expected i32'),
    ('fn f(i:i16)->u32{return 0;}','i16 only in fields'),
    ('fn f(i:i8)->u32{return 0;}','i8 only in fields'),
    ('fn f(i:u16)->u32{return 0;}','u16 only in fields'),
    (bad('write16(b,0,-1);'),'expected u32'),
    (bad('let x:u32=read16(a,false);'),'expected u32')
]
files={'test.nex':source,'in.bin':b'\x34\x12','end.nex':bad('write16(b,8191,3);'),
       'wrap.nex':bad('let x:u32=read16(a,0-1);'),
       'field.nex':'struct R{x:i16}'+bad('let x:R=R(b,8191);')}
files.update({f'e{i}.nex':s for i,(s,_) in enumerate(invalid)})
with tempfile.TemporaryDirectory() as tmp:
    path=Path(tmp)/'words.img'
    path.write_bytes(volume(files))
    src=Path(tmp)/'test.nex'
    data=Path(tmp)/'in.bin'
    src.write_text(source)
    data.write_bytes(files[data.name])
    assert subprocess.check_output(['./build/sdk/nexc',src,'--filter',data],timeout=5)==result
    with Guest(ram=16,vga='none',disk=path) as g:
        base=free(g)
        pid=g.cmd('filter test.nex in.bin out.bin',r'FILTER done=(\d+) bytes=8192')[1]
        g.expect('EXIT pid='+pid+' status=0')
        assert free(g)==base
        for key in ['end','wrap','field']:
            g.cmd('filter '+key+'.nex in.bin crash','fault 6 in '+key+'.nex')
            assert free(g)==base
        for i,(_,error) in enumerate(invalid):
            g.cmd(f'build e{i}.nex',error)
            g.expect(r'EXIT pid=\d+ status=1')
            assert free(g)==base
        g.cmd('off','POWER OFF')
        assert g.p.wait(timeout=4)==0
    actual=versions(path)['live'].files
    assert actual['out.bin']==result and 'crash' not in actual
print('PASS narrow fields: 65536 halfwords, sign extension, packed stores, bounds and diagnostics')
