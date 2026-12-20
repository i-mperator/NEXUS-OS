"""Measure equal, verified particle updates with word indexing and NEX record views."""
import argparse
import hashlib
import json
from pathlib import Path
import random
from statistics import median
import struct
import subprocess
import tempfile
from guest import Guest
from os_live import free
from mkhome import volume
from home import versions

parser=argparse.ArgumentParser()
parser.add_argument('--trials',type=int,default=9)
parser.add_argument('--steps',type=int,default=1024)
parser.add_argument('--image',type=Path,default=Path('build/os.img'))
parser.add_argument('--output',type=Path,default=Path('build/os/record-cost.json'))
args=parser.parse_args()
assert 1<=args.trials<=12 and 1<=args.steps<=4096
body='''fn filter(src:buf,n:u32,p:buf,steps:u32)->u32 {
    copy(p,0,src,0,n);
    for step in 0..steps {
        for i in 0..511 {
%s
        }
    }
    return n;
}
'''
source={
    'word':body%'''            let j:u32=1+i*16;
            write32(p,j,read32(p,j)+read32(p,j+8));
            write32(p,j+4,read32(p,j+4)+read32(p,j+12));''',
    'view':'struct Dot {x:u32,y:u32,dx:u32,dy:u32}\n'+body%'''            let a:Dot=Dot(p,1+i*sizeof(Dot));
            a.x=a.x+a.dx;
            a.y=a.y+a.dy;'''
}

def sha(data):
    return hashlib.sha256(data).hexdigest()

rng=random.Random(7411)
data=bytearray(rng.randbytes(8192))
reference=bytearray(data)
for i in range(511):
    pos=1+i*16
    x,y,v,w=struct.unpack_from('<4I',data,pos)
    struct.pack_into('<2I',reference,pos,(x+v*args.steps)&0xffffffff,(y+w*args.steps)&0xffffffff)
result={
    'cpu':next(line.split(':',1)[1].strip() for line in Path('/proc/cpuinfo').read_text().splitlines() if line.startswith('model name')),
    'qemu':subprocess.check_output(['qemu-system-x86_64','--version'],text=True).splitlines()[0],
    'machine':'TCG, max, single CPU, 16 MiB, serial only, no AC97',
    'units':'TSC delta in guest filter process, including preemptions, excluding compilation and kernel I/O',
    'order':'warm once per profile, then alternate AB and BA',
    'input_sha256':sha(data),'output_sha256':sha(reference),'image_sha256':sha(args.image.read_bytes()),
    'steps':args.steps,'particles':511,'trials':args.trials,'profiles':{}
}

def execute(g,key,index):
    name=f'{key}{index}.bin'
    pid=g.cmd(f'filter {key}.elf input.bin {name} {args.steps}',r'FILTER done=(\d+) bytes=8192',timeout=25)[1]
    row=g.expect(rf'EXIT pid={pid} status=0 slices=(\d+) preempt=(\d+) calls=(\d+) frames=0 tsc=(\d+)\n')
    slices,preempt,calls,tsc=map(int,row.groups())
    assert slices==preempt+calls and calls==3 and tsc
    assert free(g)==base
    return dict(preemptions=preempt,syscalls=calls,run_tsc=tsc,tsc_per_update=round(tsc/(511*args.steps),3))

with tempfile.TemporaryDirectory() as tmp:
    disk=Path(tmp)/'cost.img'
    disk.write_bytes(volume({'input.bin':data,**{key+'.nex':s for key,s in source.items()}}))
    (Path(tmp)/'input.bin').write_bytes(data)
    for key,s in source.items():
        path=Path(tmp)/(key+'.nex')
        path.write_text(s)
        assert subprocess.check_output(['./build/sdk/nexc',path,'--filter',Path(tmp)/'input.bin',str(args.steps)],timeout=10)==reference
    with Guest(image=args.image,ram=16,vga='none',disk=disk) as g:
        base=free(g)
        for key,s in source.items():
            g.cmd(f'build {key}.nex',f'built {key}.elf')
            g.expect(r'EXIT pid=\d+ status=0')
            result['profiles'][key]=dict(source_sha256=sha(s.encode()),wasm_match=True,
                                         warmup=execute(g,key,0),samples=[])
        for i in range(1,args.trials+1):
            for key in list(source)[::1 if i%2 else -1]:
                sample=execute(g,key,i)
                result['profiles'][key]['samples'].append(sample)
                print(i,key,sample,flush=True)
        g.cmd('off','POWER OFF')
        assert g.p.wait(timeout=4)==0
    files=versions(disk)['live'].files
    assert files['input.bin']==data
    for key,info in result['profiles'].items():
        assert all(files[f'{key}{i}.bin']==reference for i in range(args.trials+1))
        info.update(native_match=True,elf_bytes=len(files[key+'.elf']))
        values=[x['tsc_per_update'] for x in info['samples']]
        info['tsc_per_update']=dict(median=median(values),min=min(values),max=max(values))
        print(key,info['elf_bytes'],info['tsc_per_update'])
args.output.write_text(json.dumps(result,indent=2)+'\n')
