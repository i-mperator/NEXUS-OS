"""Compare packed array fields in guest machine code and Wasm to a byte oracle."""
from pathlib import Path
import random
import struct
import subprocess
import tempfile

from guest import Guest
from os_live import free
from mkhome import volume
from home import versions

source = '''
const N:u32=match(3){3=>97,_=>0};
struct Grid {
    tag:u8, order:[u8;N], value:[i8;N], low:[u16;N], delta:[i16;N],
    word:[u32;N], wide:[i32;N], flag:[bool;N], last:[u16;1]
}
struct Index { cells:[u8;countof(Grid,order)] }
fn mark(out:buf,digit:u32,k:u32)->u32 {
    write(out,0,10*read(out,0)+digit);
    return k;
}
fn fetch(g:Grid,i:u32)->u32 {return g.word[g.order[i]];}
fn filter(src:buf,n:u32,dst:buf)->u32 {
    let g:Grid=Grid(dst,n-sizeof(Grid));
    let a:Index=Index(dst,n-sizeof(Grid)+offsetof(Grid,order));
    g.tag=0x5a;
    g.last[0]=sizeof(Index);
    for i in 0..countof(Grid,word) {
        let v:u32=read32(src,1+4*i);
        a.cells[i]=(i*5+3)%N;
        g.value[i]=i32(v);
        g.low[i]=v;
        g.delta[i]=i32(v);
        g.word[i]=v;
        g.wide[i]=i32(v);
        g.flag[i]=g.value[i]<0 && g.delta[i]<0;
    }
    g.word[g.order[mark(dst,1,0)]]=mark(dst,2,0xfedcba98);
    for i in 0..N {
        let at:u32=1+i*8;
        write32(dst,at,fetch(g,i));
        let v:i32=g.value[i]+g.delta[i]+g.wide[i]+i32(g.low[i]);
        write32(dst,at+4,u32(g.flag[i] ? -v : v));
    }
    if n<countof(Grid,word) && g.word[n]!=0 {return 0;}
    return n;
}
'''
small = 'struct P { cells:[u16;2], guard:u32 } '
invalid = [
    ('struct X {x:[u8;0]}', 'array length must be positive'),
    ('struct X {x:[u32;0xffffffff]}', 'record exceeds 20480 bytes'),
    ('struct X {x:[i16;10240],f:bool}', 'record exceeds 20480 bytes'),
    ('struct X {x:[u8;true]}', 'expected u32'),
    ('struct X {x:[u8;1}', 'expected closing bracket'),
    ('struct X {x:[u8;8193]} fn filter(a:buf,n:u32,b:buf)->u32{let q:X=X(a,0);return 1;}',
     'record exceeds buffer'),
]
for stmt, reason in [
    ('q.cells=1;', 'array field needs an index'),
    ('q.cells[countof(P,cells)]=1;', 'array index out of bounds'),
    ('q.guard=q.cells[0xffffffff];', 'array index out of bounds'),
    ('q.guard[0]=1;', 'expected array field'),
    ('q.guard=countof(P,guard);', 'expected array field'),
    ('q.cells[i32(0)]=1;', 'expected u32'),
    ('q.cells[0]=true;', 'expected u32'),
]:
    invalid.append((small+'fn f(q:P)->u32{'+stmt+'return 0;}', reason))

def fault(action):
    return small+'fn filter(a:buf,n:u32,b:buf)->u32{let q:P=P(b,0);'+action+'return 8;}'

# The first invalid index still points inside P. A buffer-only check misses it.
faults = {
    'load': fault('q.guard=q.cells[n/4096];'),
    'store': fault('q.cells[n/4096]=42;'),
    'wrap': fault('q.cells[n+0xffffdfff]=7;'),
    'short': fault('let p:P=P(b,n-7);'),
}

rng = random.Random(1381)
data = bytes(rng.randrange(256) for _ in range(8192))
bins = struct.pack('<256H', *(data.count(bytes([k])) for k in range(256)))
n = 97
result = bytearray(8192)
start = len(result) - (1 + n*15 + 2)
result[0] = 12
result[start] = 0x5a
struct.pack_into('<H', result, len(result)-2, n)
words = [struct.unpack_from('<I', data, 1+4*i)[0] for i in range(n)]
for i, v in enumerate(words):
    order = (i*5+3) % n
    s8 = (v & 255) - 256 * bool(v & 128)
    s16 = (v & 65535) - 65536 * bool(v & 32768)
    active = s8 < 0 and s16 < 0
    base = start + 1
    result[base+i] = order
    result[base+n+i] = v & 255
    for offset in (2, 4):
        struct.pack_into('<H', result, base+offset*n+2*i, v & 65535)
    struct.pack_into('<I', result, base+6*n+4*i, 0xfedcba98 if i==3 else v)
    struct.pack_into('<I', result, base+10*n+4*i, v)
    result[base+14*n+i] = int(active)
    total = s8+s16+v+(v & 65535)
    struct.pack_into('<II', result, 1+8*i, 0xfedcba98 if order==3 else words[order],
                     (-total if active else total) & 0xffffffff)

sdk = Path('build/sdk')
with tempfile.TemporaryDirectory() as tmp:
    root = Path(tmp)
    disk = root/'arrays.img'
    inputs = {'grid.nex':source, 'draft.nex':(sdk/'examples/histogram.nex').read_text(),
              'input.bin':data}
    inputs.update({f'e{i}.nex':s for i,(s,_) in enumerate(invalid)})
    inputs.update({key+'.nex':s for key,s in faults.items()})
    disk.write_bytes(volume(inputs))
    (root/'input.bin').write_bytes(data)
    expected = {'grid':result, 'draft':bins}
    for key, output in expected.items():
        path = root/(key+'.nex')
        path.write_text(inputs[path.name])
        actual = subprocess.check_output([sdk/'nexc', path, '--filter', root/'input.bin'], timeout=6)
        assert actual == output, key
    with Guest(ram=16, vga='none', disk=disk) as g:
        base_free = free(g)
        for key, output in expected.items():
            pid = g.cmd(f'filter {key}.nex input.bin {key}.bin',
                        rf'FILTER done=(\d+) bytes={len(output)}')[1]
            g.expect('EXIT pid='+pid+' status=0')
            assert free(g) == base_free, key
        # Repeat the short example from the guest language guide.
        g.cmd('write sample.txt BANANA', 'saved revision')
        pid = g.cmd('filter draft.nex sample.txt counts.bin', r'FILTER done=(\d+) bytes=512')[1]
        g.expect('EXIT pid='+pid+' status=0')
        assert free(g) == base_free
        for key in faults:
            g.cmd(f'filter {key}.nex input.bin crash', 'fault 6 in '+key+'.nex')
            assert free(g) == base_free, key
        for i, (_, reason) in enumerate(invalid):
            g.cmd(f'build e{i}.nex', reason)
            g.expect(r'EXIT pid=\d+ status=1')
            assert free(g) == base_free, i
        g.cmd('off', 'POWER OFF')
        assert g.p.wait(timeout=4) == 0 and 'PANIC' not in g.log
    saved = versions(disk)['live'].files
    assert saved['input.bin'] == data and 'crash' not in saved
    assert saved['sample.txt'] == b'BANANA'
    assert saved['counts.bin'] == struct.pack('<256H', *(b'BANANA'.count(bytes([k])) for k in range(256)))
    for key, output in expected.items():
        assert saved[key+'.bin'] == output, key
print('PASS packed arrays, nested indices, histogram, bounds traps and guest diagnostics')
