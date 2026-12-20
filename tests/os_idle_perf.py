"""Compare the cost of leaving the same static drawing open in different NEXUS builds."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import platform
from statistics import median
import subprocess
import tempfile
import time
from guest import Guest
from os_live import free
from mkhome import volume


def sha(raw):
    return hashlib.sha256(raw).hexdigest()


def sample(g):
    stats = g.cmd('ps 2', r'task 2  calls=(\d+) preempt=(\d+) frames=(\d+) tsc=(\d+)\n')
    fields = Path(f'/proc/{g.p.pid}/stat').read_text().rsplit(')', 1)[1].split()
    return int(fields[11])+int(fields[12]), time.perf_counter(), list(map(int, stats.groups()))


def visible(g):
    crc = g.cmd('scene', r'canvas pid=2 frames=\d+ visible crc=([0-9A-F]{8})')[1]
    path = Path(g.temp.name, 'drawing.ppm')
    g.call('screendump', filename=str(path))
    data = path.read_bytes().split(b'\n', 3)[-1]
    assert len(data) == 1024*768*3
    rgb = b''.join(data[3*(1024*y+189):3*(1024*y+829)] for y in range(178, 562))
    return dict(pixels_crc32=crc, rgb_sha256=sha(rgb))


def run(image, disk, info):
    with Guest(image=image, disk=disk, ram=16, rtc='2026-12-20T08:13:00') as g:
        base = free(g)
        g.move(-471,127)
        g.cmd('demo glass', 'STAGE first pid=2')
        # Arm the undo icon before taking the reference. The artwork
        # returns to the original bytes, the undo button stays enabled.
        time.sleep(.15)
        g.key('r')
        g.key('ctrl+z')
        time.sleep(.35)
        canvas = visible(g)
        assert canvas == result.setdefault('drawing', canvas)
        cpu0, start, before = sample(g)
        time.sleep(args.seconds)
        cpu1, end, after = sample(g)
        stats = dict(zip(('calls', 'preemptions', 'frames', 'user_tsc'), (b-a for a,b in zip(before, after))))
        assert min(stats.values()) >= 0
        if stats['frames']:
            assert stats['calls'] and stats['user_tsc']
        else:
            assert not any(stats.values())
        dt = end-start
        stats.update(cpu_ticks=cpu1-cpu0, elapsed=round(dt,4),
                     cpu_percent=round(100*(cpu1-cpu0)/(units*dt), 3),
                     fps=round(stats['frames']/dt, 3))
        assert visible(g) == canvas
        g.key('r')
        time.sleep(.12)
        changed = visible(g)
        assert changed != canvas and changed == result.setdefault('changed', changed)
        g.key('ctrl+z')
        time.sleep(.12)
        assert visible(g) == canvas
        g.key('q')
        g.expect('KILL pid=2')
        assert free(g) == base
        info['trials'].append(stats)
        print(image.name, stats, flush=True)


parser = argparse.ArgumentParser()
parser.add_argument('images', nargs='+', type=Path)
parser.add_argument('--trials', type=int, default=5)
parser.add_argument('--seconds', type=float, default=3.0)
parser.add_argument('--output', type=Path, default=Path('build/os/idle.json'))
args = parser.parse_args()
assert args.trials>=1 and args.seconds>=1 and len({p.name for p in args.images})==len(args.images)
units = os.sysconf('SC_CLK_TCK')
result = dict(kernel=platform.release(), cpu=next(s.split(':')[-1].strip() for s in
              Path('/proc/cpuinfo').read_text().splitlines() if s.startswith('model name')),
              qemu=subprocess.check_output(['qemu-system-x86_64','-version'], text=True).splitlines()[0],
              mode='TCG -cpu max -vga std -display none', clock_ticks_per_second=units,
              ram_mib=16, audio=False, seconds=args.seconds, trials=args.trials, images={})
with tempfile.TemporaryDirectory() as tmp:
    for trial in range(args.trials):
        for image in args.images[::1 if trial%2==0 else -1]:
            info = result['images'].setdefault(image.name, dict(sha256=sha(image.read_bytes()), trials=[]))
            disk = Path(tmp)/'idle.img'
            disk.write_bytes(volume({}))
            run(image, disk, info)
for name, info in result['images'].items():
    for key in ('cpu_percent','fps'):
        values = [x[key] for x in info['trials']]
        info[key] = dict(median=median(values), min=min(values), max=max(values))
        print(name, key, info[key])
args.output.write_text(json.dumps(result, indent=2)+'\n')
