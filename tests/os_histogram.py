"""Verify the document graph, raw Home output and terminal summary against bytes."""
from collections import Counter
from pathlib import Path
import struct
import subprocess
import tempfile
import time

from guest import Guest
from os_live import free
from mkhome import volume
from home import versions


def table(data):
    counts = Counter(data)
    return struct.pack('<256H', *(counts[i] for i in range(256)))


def done(g, baseline):
    pid = g.expect(r'FILTER done=(\d+) bytes=512\n')[1]
    g.expect('EXIT pid='+pid+' status=0')
    assert free(g) == baseline


def keys(g, sequence):
    for k in sequence.split():
        g.key(k)


# Window origin (150,87), client origin (152,128), plot width one pixel per byte.
LEFT = 152+354+45
TOP = 128+158
HEIGHT = 112
MINT = bytes.fromhex('65e3b2')
BLUE = bytes.fromhex('8dbff9')
AMBER = bytes.fromhex('ffac69')


def check_plot(g, data, selected, name):
    time.sleep(.2)
    assert g.screenshot(f'build/os/{name}.png') == (1024, 768)
    rgb = Path(g.temp.name, 'screen.ppm').read_bytes().split(b'\n', 3)[3]
    counts = Counter(data)
    peak = max(counts.values(), default=1)
    for i in range(256):
        bar = AMBER if i == selected else MINT if 32 <= i < 127 else BLUE
        height = (counts[i]*HEIGHT+peak-1)//peak
        for y in range(HEIGHT):
            offset = ((TOP+y)*1024+LEFT+i)*3
            pixel = rgb[offset:offset+3]
            if y >= HEIGHT-height:
                assert pixel == bar, (name, i, y, pixel)
            else:
                assert pixel not in (AMBER, BLUE, MINT), (name, i, y, pixel)
    offset = ((TOP+HEIGHT)*1024+LEFT+selected)*3
    assert rgb[offset:offset+3] == AMBER


samples = {'sample':b'BANANA', 'raw':b'\0\x80\xff\xff\r\n', 'empty':b'',
           'full':bytes(range(256))*32, 'last':b'\xff'*8192}
with tempfile.TemporaryDirectory() as tmp:
    disk = Path(tmp)/'counts.img'
    originals = {**samples, 'histogram1.bin':b'keep', 'histogram.nex':b'user draft'}
    disk.write_bytes(volume(originals))
    with Guest(ram=16, disk=disk) as g:
        baseline = free(g)
        g.move(-471,127)
        keys(g, 'f12 tab down down down down ret')
        done(g, baseline)
        check_plot(g, samples['sample'], 65, 'histogram')
        g.key('pgdn')
        check_plot(g, samples['sample'], 66, 'histogram-step')
        dx, dy = LEFT+78-41, TOP+30-511
        g.move(dx,dy)
        g.click()
        g.move(-dx,-dy)
        check_plot(g, samples['sample'], 78, 'histogram-pick')
        keys(g, 'h pgdn')
        time.sleep(.2)
        g.screenshot('build/os/hex.png')
        keys(g, 'spc spc h')
        check_plot(g, samples['sample'], 78, 'histogram-back')
        keys(g, 's ret')
        g.expect('HOME commit=2\n')
        keys(g, 'right ret')
        done(g, baseline)
        check_plot(g, samples['raw'], 255, 'histogram-raw')
        keys(g, 'right ret')
        done(g, baseline)
        check_plot(g, samples['empty'], 0, 'histogram-empty')
        keys(g, 'esc')
        for name, data in samples.items():
            counts = Counter(data)
            peak = max(range(256), key=counts.__getitem__)
            summary = f'distinct={len(counts)} peak={peak} count={counts[peak]}'
            g.cmd('filter histogram '+name, 'histogram '+summary)
            done(g, baseline)
            g.cmd(f'filter histogram {name} {name}.bin', f'filter saved {name}.bin')
            done(g, baseline)
        g.cmd('filter histogram raw sample.bin', 'filter: destination in use')
        g.cmd('off', 'POWER OFF')
        assert g.p.wait(timeout=4) == 0 and 'PANIC' not in g.log
    files = versions(disk)['live'].files
    for name, original in originals.items():
        assert files[name] == original, name
    assert files['histogram2.bin'] == table(samples['sample'])
    for name, data in samples.items():
        src = Path(tmp)/name
        src.write_bytes(data)
        host = subprocess.check_output(['./build/sdk/nexc', 'build/sdk/examples/histogram.nex',
                                        '--filter', src], timeout=7)
        assert files[name+'.bin'] == host == table(data), name
    assert not any(name.endswith('.elf') for name in files)

print('PASS histogram: bar pixels, pointer and keyboard selection, Home bytes, summary, host parity')
