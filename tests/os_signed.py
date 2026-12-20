"""Signed x86 arithmetic against Python integers and checked Wasm on byte buffers."""
from pathlib import Path
import random
import struct
import subprocess
import tempfile
from guest import Guest
from os_live import free
from mkhome import volume
from home import versions

rng=random.Random(0x8855)
operations=[
    'a+b','a-b','a*b','a<<k','a>>k','a/-37','a%-37','a/-1','a%-1','-a','~a',
    'a>>31','a/8','a%8','compare(a,b)','calculate(a,b)'
]
source='''
const M:i32=-2147483648;
const End:i32=~i32(2147483648);
const Zero:i32=M%-1;
const Flag:bool=M/-1==M && -3/2 == -1 && -3%2 == -1 && (-5>>1)==-3 && 0>M;
fn read32(p:buf,i:u32)->i32 {
    return i32(read(p,i)|(read(p,i+1)<<8)|(read(p,i+2)<<16)|(read(p,i+3)<<24));
}
fn store(p:buf,i:u32,x:i32)->u32 {
    let v:u32=u32(x);
    for j in 0..4 {write(p,i+j,v>>(8*j));}
    return i+4;
}
fn compare(a:i32,b:i32)->i32 {
    if 0<a && a>b {return 1;}
    if a<b {return -1;}
    if a>=b && b<=a && a!=b {return 2;}
    return 0;
}
fn calculate(a:i32,b:i32)->i32 {
    let v:i32=0;
    for i in -5..4 {if i == -2 {continue;} v=v+i;}
    for i in (End-1)..End {v=v+1;}
    for i in 0..-1 {return M;}
    if Flag && Zero==0 && End==2147483647 {return (a|b) ^ (a&~b) ^ v;}
    return 0;
}
fn filter(p:buf,n:u32,q:buf)->u32 {
    let i:u32=0;
    for j in 0..n/8 {
        let a:i32=read32(p,j*8);
        let b:i32=read32(p,j*8+4);
        let k:u32=u32(b);
''' + ''.join('i=store(q,i,'+op+');\n' for op in operations)+'''
    }
    return i;
}'''
def expected(a,b):
    def div(x,y):
        return (abs(x)//abs(y))*(-1 if (x<0)!=(y<0) else 1)
    compare=(1 if a>0 else 2) if a>b else -1 if a<b else 0
    values=[a+b,a-b,a*b,a<<(b&31),a>>(b&31),div(a,-37),a+37*div(a,-37),
            -a,0,-a,~a,a>>31,div(a,8),a-8*div(a,8),compare,(a|b)^(a&~b)^(-6)]
    return struct.pack('<16I',*(v&0xffffffff for v in values))
edge=[-2147483648,-2147483647,-10000000,-37,-33,-32,-31,-2,-1,0,1,2,30,31,32,33,37,127,128,255,2147483646,2147483647]
pairs=[(a,b) for a in edge for b in edge]
while len(pairs)<1024:
    pairs.append(tuple(rng.randint(-2**31,2**31-1) for _ in range(2)))
def shut(g):
    g.cmd('off','POWER OFF')
    g.p.wait(timeout=4)

with tempfile.TemporaryDirectory() as tmp:
    path=Path(tmp)/'signed.img'
    code=Path(tmp)/'signed.nex'
    code.write_text(source)
    raw=Path(tmp)/'input'
    files={'signed.nex':source,'scalar.nex':'fn eval(n:i32)->i32 {return -n;}',
           'old.nex':'fn i32(i32:u32)->u32{return i32+1;} fn test()->u32{return i32(31);}'}
    answers={}
    for i in range(8):
        chunk=pairs[128*i:128*i+128]
        inputs=b''.join(struct.pack('<ii',*ab) for ab in chunk)
        files[f'input{i}']=inputs
        raw.write_bytes(inputs)
        data=b''.join(expected(*ab) for ab in chunk)
        answers[f'out{i}']=data
        assert subprocess.check_output(['./build/sdk/nexc',code,'--filter',raw],timeout=4)==data
    path.write_bytes(volume(files))
    with Guest(ram=16,vga='none',disk=path) as g:
        base=free(g)
        g.cmd('build signed.nex','built signed.elf')
        g.expect(r'EXIT pid=\d+ status=0')
        for i in range(8):
            g.cmd(f'filter signed.elf input{i} out{i}',r'FILTER done=\d+ bytes=8192')
            g.expect(r'EXIT pid=\d+ status=0')
            assert free(g)==base
        g.cmd('build scalar.nex -2147483648','result = -2147483648\n')
        g.cmd('run scalar.elf -19','result = 19\n')
        g.cmd('run scalar.elf 1','result = -1\n')
        g.cmd('run scalar.elf -2147483649','usage: run')
        g.cmd('build old.nex 1','result = 32\n')
        shut(g)
    disk=versions(path)['live'].files
    for name,want in answers.items():
        data=disk[name]
        for j in range(len(data)//4):
            k=j*4
            assert data[k:k+4]==want[k:k+4],(name,operations[j%16],j//16,data[k:k+4],want[k:k+4])
    # New builtins operate on little endian byte offsets. The first
    # program above intentionally shadows read32 to check compatibility.
    words="""
    fn record(p:buf,x:u32)->u32 {write(p,0,10*read(p,0)+x);return x;}
    fn filter(p:buf,n:u32,q:buf)->u32 {
        let c:u32=div_or(record(q,1)*18,record(q,2),rem_or(record(q,3),0,99));
        write32(q,1,(c<<24)|0x0321ba);
        if read32(q,0)!=0x0321ba7b || read(q,4)!=9 {return 1;}
        for i in 0..n/8 {
            let a:u32=read32(p,i*8);
            let b:u32=read32(p,i*8+4);
            write32(q,i*16,u32(div_or(i32(a),i32(b),13)));
            write32(q,i*16+4,u32(rem_or(i32(a),i32(b),-13)));
            write32(q,i*16+8,div_or(a,b,0xffff1234));
            write32(q,i*16+12,rem_or(a,b,0xacdcffff));
        }
        return n*2;
    }
    """
    def dynamic(a,b):
        q=abs(a)//abs(b)*(-1 if (a<0)!=(b<0) else 1) if b else 13
        r=a-q*b if b else -13
        u=a&0xffffffff
        v=b&0xffffffff
        return struct.pack('<iiII',q if q<2**31 else -2**31,r,
                           u//v if v else 0xffff1234,u%v if v else 0xacdcffff)
    files={'words.nex':words}
    answers={}
    code.write_text(words)
    for i in range(2):
        chunk=pairs[512*i:512*i+512]
        inputs=b''.join(struct.pack('<ii',*ab) for ab in chunk)
        files[f'input{i}']=inputs
        raw.write_bytes(inputs)
        data=b''.join(dynamic(*ab) for ab in chunk)
        assert subprocess.check_output(['./build/sdk/nexc',code,'--filter',raw],timeout=4)==data
        answers[f'out{i}']=data
    for i,op in enumerate(['read32(p,8190)','read32(q,0xffffffff)','write32(p,8191,42)','write32(q,0-3,42)']):
        body=op+';return 0;' if op.startswith('write') else 'return '+op+';'
        files[f'o{i}.nex']='fn filter(p:buf,n:u32,q:buf)->u32 {'+body+'}'
    path.write_bytes(volume(files))
    with Guest(ram=16,vga='none',disk=path) as g:
        base=free(g)
        for i in range(2):
            g.cmd(f'filter words.nex input{i} out{i}',r'FILTER done=\d+ bytes=8192')
            g.expect(r'EXIT pid=\d+ status=0')
            assert free(g)==base
        for i in range(4):
            g.cmd(f'filter o{i}.nex input0 crash',f'fault 6 in o{i}.nex')
            assert free(g)==base
        shut(g)
    disk=versions(path)['live'].files
    assert 'crash' not in disk
    for name,want in answers.items():
        assert disk[name]==want,name
    bad=[
        ('let a:i32=2147483648;','expected i32'),
        ('let a:i32=-2147483649;','negative integer out of range'),
        ('let a:u32=-1;','expected u32'),
        ('let a:i32=-n;','expected i32'),
        ('let a:i32=i32(true);','expected u32 or i32'),
        ('let a:i32=i32(n)>>-1;','binary operands'),
        ('let a:i32=i32(n)+n;','binary operands'),
        ('for i in -3..n {}','binary operands'),
        ('let a:i32=div_or(n,1,-1);','division expects'),
        ('let a:u32=rem_or(1,n,true);','division expects'),
        ('let a:u32=read32(n,1);','expected buf')
    ]
    path.write_bytes(volume({f'e{i}.nex':'fn test(n:u32)->u32{'+s+'return 0;}' for i,(s,_) in enumerate(bad)}))
    with Guest(ram=16,vga='none',disk=path) as g:
        base=free(g)
        for i,(_,msg) in enumerate(bad):
            g.cmd(f'build e{i}.nex',msg)
            g.expect(r'EXIT pid=\d+ status=1')
            assert free(g)==base
        shut(g)
    print('PASS signed NEX: 20480 guest/Wasm results vs Python, checked words, signed CLI, old names and type errors')
