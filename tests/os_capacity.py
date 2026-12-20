"""Exercise the compiler handoff at the exact limit of the task table."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import tempfile
from guest import Guest
from os_live import free
from mkhome import volume
from home import versions

parser=argparse.ArgumentParser()
parser.add_argument('--previous',type=Path)
parser.add_argument('--image',type=Path,default=Path('build/os.img'))
parser.add_argument('--output',type=Path)
args=parser.parse_args()

def run(image,old):
    files={'a.nex':'fn a(n:u32)->u32{return n*5;}',
           'good.nex':'fn filter(a:buf,n:u32,b:buf)->u32 {copy(b,0,a,0,n);return n;}',
           'bad.nex':'fn f()->u32{return missing;}','data':'тест'}
    report={'image_sha256':hashlib.sha256(image.read_bytes()).hexdigest(),'slots':16}
    with tempfile.TemporaryDirectory() as tmp:
        disk=Path(tmp)/'capacity.img'
        disk.write_bytes(volume(files))
        with Guest(ram=16,vga='none',image=image,disk=disk) as g:
            base=free(g)
            def hold():
                return g.cmd('run ticker 60',r'started #(\d+) ')[1]
            def release(pid):
                g.cmd('kill '+pid,'stopped #'+pid)
            keep=[hold() for i in range(14)]
            taken=free(g)
            start=g.pos
            if old:
                g.cmd('pair @ask @reply 7 11',r'PAIR cancelled=\d+,\d+\n')
            else:
                pids=g.cmd('pair @ask @reply 7 11',r'PAIR ready=(\d+),(\d+)\n').groups()
                for pid in pids:
                    pattern=rf'EXIT pid={pid} status=0 .*calls=\d+ frames=0 tsc=\d+\n'
                    if not re.search(pattern,g.log[start:g.pos]):
                        g.expect(pattern)
            assert free(g)==taken
            results=sorted(map(int,re.findall(r'result = (\d+)\n',g.log[start:g.pos])))
            assert results==([] if old else [49,60]),g.log[-1100:]
            report['pair_at_14']=results
            keep.append(hold())
            taken=free(g)
            g.cmd('pair @ask @reply','pair: task table full')
            start=g.pos
            compiler=g.cmd('build a.nex 37',r'EXEC pid=(\d+) name=nexc frames=')[1]
            g.expect('built a.elf')
            if old:
                g.expect('could not run result')
                g.expect('EXIT pid='+compiler+' status=0')
            else:
                program=g.expect(r'EXEC pid=(\d+) name=a.elf frames=')[1]
                assert compiler!=program
                g.expect('EXIT pid='+compiler+r' status=0 .*calls=2 frames=0 tsc=\d+\n')
                g.expect('result = 185')
                g.expect('EXIT pid='+program+r' status=0 .*calls=2 frames=0 tsc=\d+\n')
            report['build_at_15']=list(map(int,re.findall(r'result = (\d+)\n',g.log[start:g.pos])))
            assert free(g)==taken
            for i in range(4):
                destination='copy'+str(i)
                compiler=g.cmd('filter good.nex data '+destination,r'FILTER start=(\d+) name=good.nex')[1]
                if old:
                    g.expect('build: cannot start task')
                    g.expect('EXIT pid='+compiler+' status=1')
                else:
                    worker=g.expect(r'EXEC pid=(\d+) name=good.nex frames=')[1]
                    assert compiler!=worker
                    g.expect('EXIT pid='+compiler+r' status=0 .*calls=2 frames=0 tsc=\d+\n')
                    g.expect('FILTER done='+worker+' bytes=8')
                    g.expect('EXIT pid='+worker+r' status=0 .*calls=3 frames=0 tsc=\d+\n')
                assert free(g)==taken
                g.cmd('build bad.nex','unknown variable')
                g.expect(r'EXIT pid=\d+ status=1')
                assert free(g)==taken
                # Check that the just-used slot can host an ordinary process,
                # with neither compiler input nor a document grant.
                g.cmd('run nexc','use build FILE')
                g.expect(r'EXIT pid=\d+ status=1')
                g.cmd('run fault 4','document requires a grant')
                g.expect(r'EXIT pid=\d+ status=0')
                assert free(g)==taken
            keep.append(hold())
            g.cmd('ps','16 active')
            g.cmd('build a.nex','cannot start compiler')
            for pid in keep:
                release(pid)
            g.cmd('ps','0 active')
            assert free(g)==base
            report['free_pages_before_and_after']=base
            g.cmd('off','POWER OFF')
            assert g.p.wait(timeout=4)==0
        out=versions(disk)['live'].files
        assert out['a.elf'].startswith(b'\x7fELF') and 'bad.elf' not in out
        report['filters_at_15']=sum(out.get('copy'+str(i))==out['data'] for i in range(4))
        assert report['filters_at_15']==(0 if old else 4)
    return report

results={'machine':'QEMU TCG, max, 16 MiB, serial only, no AC97'}
if args.previous:
    results['before']=run(args.previous,True)
results['after']=run(args.image,False)
if args.output:
    args.output.write_text(json.dumps(results,indent=2)+'\n')
print('PASS capacity: one slot per NEX source, isolated grants, full table and reclamation')
