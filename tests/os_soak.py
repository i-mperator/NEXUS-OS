"""Repeat boot, IPC, compiler, timer and Home operations on isolated media.

Use a modest duty cycle so this can exercise uptime on a laptop. Only the
boot image is read. Home and all QMP sockets live in a temporary directory.
"""
import argparse
import hashlib
import json
from pathlib import Path
import random
import shutil
import subprocess
import tempfile
import time
from guest import Guest
from measurement import source_revision

parser=argparse.ArgumentParser()
parser.add_argument('--rounds',type=int,default=10)
parser.add_argument('--interval',type=float,default=2.0)
parser.add_argument('--name',default='soak')
parser.add_argument('--ram',type=int,default=16)
args=parser.parse_args()
rng=random.Random(1073)
report=Path('build/os')/(args.name+'.json')
if not args.name.isalnum() or not 1<=args.rounds<=10000 or not 0<=args.interval<=3600:
    raise ValueError('bad parameters')

def fib(n):
    a,b=0,1
    for _ in range(n):
        a,b=b,a+b
    return a

def read_memory(g):
    return int(g.cmd('mem',r'free (\d+) /').group(1))

def power_down(g):
    g.cmd('off','POWER OFF')
    assert g.p.wait(timeout=4)==0

def save():
    stats.update(wall_seconds=round(time.monotonic()-start,3))
    tmp=report.with_suffix('.tmp')
    tmp.write_text(json.dumps(stats,indent=2)+'\n')
    tmp.replace(report)

start=time.monotonic()
stats={'image_commit':source_revision(),
       'rounds':args.rounds,'interval':args.interval,'ram_mib':args.ram,
       'platform':subprocess.check_output(['qemu-system-x86_64','--version'],text=True).splitlines()[0],
       'started_utc':time.strftime('%Y-%m-%dT%H:%M:%SZ',time.gmtime()),
       'completed':0,'builds':0,'faults':0,'recovered':0,'status':'running'}
with tempfile.TemporaryDirectory() as tmp:
    disk=Path(tmp)/'volume.img'
    image=Path(tmp)/'os.img'
    shutil.copyfile('build/os.img',image)
    stats['image_sha256']=hashlib.sha256(image.read_bytes()).hexdigest()
    subprocess.run(['python3','tools/mkhome.py',str(disk)],check=True)
    try:
        with Guest(disk=disk,image=image,ram=args.ram,vga='none') as g:
            base=read_memory(g)
            stats.update(initial_free=base)
            save()
            for i in range(args.rounds):
                cycle=time.monotonic()
                n=rng.randrange(1,48)
                if i%19==0:
                    g.cmd('build fib.nex','built fib.elf')
                    g.expect('EXIT .*status=0')
                    stats['builds']+=1
                g.cmd('run fib.elf '+str(n),fr'result = {fib(n)}\n')
                g.expect('EXIT .*status=0')
                if i%7==0:
                    g.cmd('run fault','fault 6 in fault')
                    stats['faults']+=1
                if i%11==0:
                    g.cmd('run ticker 1','timer done')
                    g.expect('EXIT .*status=0')
                g.cmd('write cycle '+str(i),'saved revision')
                if i and i%13==0 and i%19:
                    g.cmd('undo','saved revision')
                    g.cmd('cat cycle',fr'\n{i-1}\n')
                    g.cmd('undo','saved revision')
                    stats['recovered']+=1
                g.cmd('cat cycle',fr'\n{i}\n')
                assert read_memory(g)==base
                g.cmd('ps',r'0 active ')
                stats['completed']=i+1
                stats['last_free']=base
                g.log=g.log[g.pos:]
                g.pos=0
                if i%10==0 or i+1==args.rounds: save()
                time.sleep(max(0,args.interval-(time.monotonic()-cycle)))
            stats['ticks']=int(g.cmd('uptime',r'ticks (\d+) ').group(1))
            power_down(g)
        with Guest(disk=disk,image=image,ram=args.ram,vga='none') as g:
            g.cmd('cat cycle',fr'\n{args.rounds-1}\n')
            g.cmd('run fib.elf 30','result = 832040')
            power_down(g)
        stats['status']='passed'
    except BaseException as e:
        stats.update(status='failed',error=str(e)[-2000:])
        raise
    finally:
        save()
        print(report,stats['status'],stats['completed'],flush=True)
