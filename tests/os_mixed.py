"""One private QEMU, repeated scene changes, compiler, timer, fault and AC97.

Run after 'make os'. A temporary WAV grows by ~192 kB/s. CPU-intensive
segments alternate with short stretches on the desktop with only audio active.
"""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import tempfile
import time
import wave
from guest import Guest
from measurement import source_revision

parser=argparse.ArgumentParser()
parser.add_argument('--rounds',type=int,default=5)
parser.add_argument('--rest',type=float,default=.3)
parser.add_argument('--name',default='mixed')
options=parser.parse_args()
if not 1<=options.rounds<=240 or not 0<=options.rest<=10 or not options.name.isalnum():
    raise ValueError('bad parameters')

report=Path('build/os',options.name+'.json')
start=time.monotonic()
stats=dict(image_commit=source_revision(),
           platform=subprocess.check_output(['qemu-system-x86_64','--version'],text=True).splitlines()[0],
           ram_mib=16,rounds=options.rounds,rest=options.rest,completed=0,frames=0,
           status='running',started_utc=time.strftime('%Y-%m-%dT%H:%M:%SZ',time.gmtime()))

def save():
    stats.update(wall_seconds=round(time.monotonic()-start,3))
    tmp=report.with_suffix('.tmp')
    tmp.write_text(json.dumps(stats,indent=2)+'\n')
    tmp.replace(report)

def free(g):
    return int(g.cmd('mem',r'free (\d+) /')[1])

def scene(g,pid,state='visible'):
    return int(g.cmd('scene',rf'canvas pid={pid} frames=(\d+) {state}')[1])

def sound(g):
    return int(g.cmd('music',r'music on  volume 40  bpm 104  underruns (\d+)\n')[1])

with tempfile.TemporaryDirectory() as tmp:
    image=Path(tmp,'os.img')
    disk=Path(tmp,'home.img')
    wav=Path(tmp,'mix.wav')
    shutil.copyfile('build/os.img',image)
    stats['image_sha256']=hashlib.sha256(image.read_bytes()).hexdigest()
    subprocess.run(['python3','tools/mkhome.py',str(disk)],check=True)
    try:
        with Guest(disk=disk,image=image,ram=16,wav=wav) as g:
            base=free(g)
            stats.update(initial_free=base,underruns=sound(g))
            save()
            for i in range(options.rounds):
                a=g.cmd(f'demo dunes {i}',r'STAGE first pid=(\d+)\n')[1]
                g.key('ret')
                g.key('right')
                # A compiler and a fault in other address spaces while sand is falling.
                g.cmd('build fib.nex 31','result = 1346269')
                g.expect(r'EXIT pid=\d+ status=0')
                g.cmd('run fault','fault 6 in fault')
                time.sleep(.29)
                b=g.cmd(f'run flock {i}',r'STAGE first pid=(\d+)\n')[1]
                g.key('spc')
                first=scene(g,a,'hidden')
                time.sleep(.33)
                assert first==scene(g,a,'hidden') and first>1
                birds=scene(g,b)
                assert birds>1
                g.key('tab')
                g.expect('STAGE focus pid='+a)
                g.key('r')
                time.sleep(.2)
                second=scene(g,a)
                assert second>first
                g.key('q')
                g.expect('KILL pid='+a)
                g.key('q')
                g.expect('KILL pid='+b)
                g.key('esc')
                g.cmd('ps',r'0 active ')
                stats.update(last_free=free(g),underruns=sound(g))
                assert stats['last_free']==base
                stats['completed']=i+1
                stats['frames']+=second+birds
                save()
                if (i+1)%10==0: print('completed',i+1,'underruns',stats['underruns'],flush=True)
                g.log=g.log[g.pos:]
                g.pos=0
                time.sleep(options.rest)
            stats['ticks']=int(g.cmd('uptime',r'ticks (\d+) ')[1])
            g.cmd('off','POWER OFF')
            assert g.p.wait(timeout=4)==0
        with wave.open(str(wav)) as f:
            assert f.getframerate()==48000 and f.getnchannels()==2
            stats['stereo_frames']=f.getnframes()
            assert f.getnframes()>options.rounds*48000
        with Guest(disk=disk,image=image,ram=16,vga='none') as g:
            g.cmd('run fib.elf 32','result = 2178309')
            g.cmd('off','POWER OFF')
            assert g.p.wait(timeout=4)==0
        stats.update(status='passed')
    except BaseException:
        stats.update(status='failed')
        raise
    finally:
        save()
print(report,stats['status'],stats['completed'],'rounds, underruns',stats.get('underruns'))
