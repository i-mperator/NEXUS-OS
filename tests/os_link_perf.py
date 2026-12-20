"""A/B test NEX project size. Both PCs read identical sources from Home."""
import argparse
import hashlib
import json
from pathlib import Path
from statistics import median
import tempfile
from guest import Guest
from os_live import free
from mkhome import volume
from home import versions

parser=argparse.ArgumentParser()
parser.add_argument('images',nargs=2,type=Path)
parser.add_argument('--trials',type=int,default=9)
parser.add_argument('--out',type=Path,default=Path('build/os/link-cost.json'))
args=parser.parse_args()
assert 3<=args.trials<=25
shapes='use "shapes.nex";'
sources={
    'one':shapes+'fn root(x:u32)->u32{return isqrt(x);}',
    'line':shapes+'fn draw(p:buf,k:u32,t:u32)->u32{return line(p,0,95,159,0,45)-160;}',
    'badge':shapes+'''fn draw(p:buf,k:u32,t:u32)->u32 {
        let n:u32=clear(p,6);
        n=n+disc(p,80,48,29,81)+line(p,33,48,127,48,240);
        n=n+ring(p,80,48,30,225)+rect(p,79,20,3,56,224);
        if n>15360 {return 0;}
        return 1;
    }''',
    'trig':'use "math.nex";fn f(x:u32)->u32{return magnitude(clamp(sin256(x),-20,20)+cos256(x))+isqrt(x);}',
    'single':Path('examples/beacons.nex').read_text()
}
lib={name+'.nex':Path('build/sdk/nexlib',name+'.nex').read_text().replace('use "@','use "')
     for name in ['math','canvas','shapes']}
files={**lib,**{name+'.nex':s for name,s in sources.items()}}
assert len(files)==len(lib)+len(sources)
def sha(b): return hashlib.sha256(b).hexdigest()

def sample(image,tmp):
    results={name:[] for name in sources}
    path=Path(tmp)/'link.img'
    path.write_bytes(volume(files))
    with Guest(ram=16,image=image,disk=path,vga='none') as g:
        base=free(g)
        for i in range(args.trials+1):
            for name in list(sources)[::1 if i%2 else -1]:
                start=g.cmd(f'build {name}.nex',r'EXEC pid=(\d+) name=nexc frames=(\d+) cpl=3\n')
                pid,pages=map(int,start.groups())
                g.expect(f'built {name}.elf')
                end=g.expect(rf'EXIT pid={pid} status=0 .*tsc=(\d+)\n')
                if i: results[name].append(int(end[1]))
        assert free(g)==base
        g.cmd('run one.elf 123456','result = 351\n')
        g.cmd('off','POWER OFF')
        assert g.p.wait(timeout=4)==0
    data=versions(path)['live'].files
    assert all(data[f]==v.encode() for f,v in files.items())
    return {'image':image.name,'sha256':sha(image.read_bytes()),'compiler_initial_pages':pages,'programs':{
        name:{'bytes':len(data[name+'.elf']),'elf_sha256':sha(data[name+'.elf']),
              'median_tsc':median(times),'tsc':times} for name,times in results.items()}}

with tempfile.TemporaryDirectory() as tmp:
    views=[sample(image,tmp) for image in args.images]
    for name in sources:
        a,b=[r['programs'][name] for r in views]
        print(name,a['bytes'],b['bytes'],a['median_tsc'],b['median_tsc'])
        if name in ('trig','single'): assert a['elf_sha256']==b['elf_sha256']
        else: assert b['bytes']<a['bytes']
    report={'test':'QEMU TCG, cpu max, 16 MiB, serial only, no AC97',
            'metric':'ELF bytes on Home and per-task TSC in nexc only. Excludes kernel I/O and publication.',
            'trials':args.trials,'warmup':1,'sources':{f:sha(v.encode()) for f,v in files.items()},
            'runs':views}
    args.out.write_text(json.dumps(report,indent=2)+'\n')
