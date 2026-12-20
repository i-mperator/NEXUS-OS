"""Observe nexc after N_INPUT with ps, cross-check actual free pages."""
import argparse
import hashlib
import json
from pathlib import Path
import tempfile
from guest import Guest
from os_live import free
from mkhome import volume
from home import versions

parser=argparse.ArgumentParser()
parser.add_argument('images',nargs='+',type=Path)
parser.add_argument('--out',type=Path,default=Path('build/os/module-pages.json'))
args=parser.parse_args()
sizes=[64,4095,4096,4097,8191,8192]
def measure(image,tmp):
    path=Path(tmp)/'compiler.img'
    files={f's{i}.nex':'fn n()->u32{return 1;}'.ljust(i) for i in sizes}
    path.write_bytes(volume(files))
    result={'image':image.name,'sha256':hashlib.sha256(image.read_bytes()).hexdigest(),'sources':[]}
    with Guest(image=image,ram=16,vga='none',disk=path) as g:
        baseline=free(g)
        pid=0
        # A compiler yields to the shell after each syscall. Terminal
        # polling handles at most 64 bytes per turn. The UART can split a
        # delivery earlier, so confirm the exact boundary using ps PID.
        def step(cmd):
            g.send((cmd+'\n').ljust(64)+f'pause {pid}\n')
            g.expect(f'PAUSE pid={pid}\n|no such task')
            return g.cmd(f'ps {pid}',rf'#{pid} nexc  paused  (\d+) KiB  \d+ slices\ntask {pid}  calls=(\d+) |no such task')
        for size in sizes:
            for attempt in range(1,31):
                pid+=1
                mark=g.pos
                measured=step(f'build s{size}.nex')
                for _ in range(5):
                    if measured[2]!='0': break
                    measured=step(f'resume {pid}')
                if measured[2]=='1':
                    pages=baseline-free(g)
                    assert pages*4==int(measured[1]),measured[0]
                    result['sources'].append(dict(bytes=size,pages=pages,KiB=pages*4,attempts=attempt))
                if measured[1]:
                    g.cmd(f'resume {pid}',f'EXIT pid={pid} status=0')
                assert free(g)==baseline
                assert f'EXIT pid={pid} status=0' in g.log[mark:],g.log[-500:]
                if measured[2]=='1': break
            else: raise AssertionError('No sample immediately after N_INPUT')
        g.cmd('off','POWER OFF')
        assert g.p.wait(timeout=4)==0
    files=versions(path)['live'].files
    programs={files[f's{i}.elf'] for i in sizes}
    assert len(programs)==1
    result['elf_sha256']=hashlib.sha256(programs.pop()).hexdigest()
    return result

with tempfile.TemporaryDirectory() as tmp:
    runs=[measure(img,tmp) for img in args.images]
    assert len({r['elf_sha256'] for r in runs})==1
    report={'test':'ps PID immediately after N_INPUT, checked against free pages',
            'guest':'QEMU TCG, cpu max, 16 MiB, serial only, no AC97',
            'unit':'4 KiB pages held by compiler including image, page tables, source and stack',
            'runs':runs}
    args.out.write_text(json.dumps(report,indent=2)+'\n')
    for r in runs:
        print(r['image'],[(s['bytes'],s['KiB']) for s in r['sources']])
