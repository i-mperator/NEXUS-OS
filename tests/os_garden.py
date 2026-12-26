"""Compare the garden's guest pixels and palette against the pinned SDK."""
from pathlib import Path
import subprocess
import tempfile
import time
import zlib

from guest import Guest
from os_live import free
from mkhome import volume

preview = """
import {readProject} from './build/sdk/tools/project.mjs'
import {liveProgram} from './build/sdk/core/live.mjs'
const [frames,switchAt]=process.argv.slice(1).map(Number)
const app=liveProgram(readProject('build/sdk/examples/garden.nex',{library:true}))
let frame
for(let t=0;t<frames;t++) frame=app.next(t===switchAt ? 16 : 0)
process.stdout.write(frame)
const colors=Buffer.alloc(48)
app.inks.forEach((v,i)=>colors.writeUIntBE(v,i*3,3))
process.stdout.write(colors)
"""


def check_frame(guest, switch_at=-1):
    time.sleep(.16)
    match = guest.cmd('scene', r'frames=(\d+) paused crc=([0-9A-F]{8})')
    n = int(match[1])
    assert n > max(switch_at, 0)
    data = subprocess.check_output(['node', '--input-type=module', '-e', preview,
                                    str(n), str(switch_at)], timeout=8)
    pixels, colors = data[:-48], data[-48:]
    assert len(pixels) == 160 * 96 and max(pixels) < 16
    assert zlib.crc32(pixels) == int(match[2], 16), (n, match[2], hex(zlib.crc32(pixels)))
    assert guest.screenshot('build/os/garden.png') == (1024, 768)
    rgb = Path(guest.temp.name, 'screen.ppm').read_bytes().split(b'\n', 3)[3]
    for y in range(96):
        row = b''.join(colors[i*3:i*3+3]*4 for i in pixels[y*160:y*160+160])
        for offset in range(4):
            start = ((178 + y*4 + offset)*1024 + 189)*3
            assert row == rgb[start:start+len(row)], (n, y, offset)
    return n


with tempfile.TemporaryDirectory() as tmp:
    disk = Path(tmp) / 'garden.img'
    original = volume({'garden.nex': 'private draft', 'garden.elf': 'keep'})
    disk.write_bytes(original)
    with Guest(ram=16, disk=disk) as g:
        baseline = free(g)
        g.move(-471, 127)
        for key in 'ctrl+k g a r d e n ret'.split():
            g.key(key)
        g.expect(r'NEXC  garden\.nex  \(n=0, RAM\)')
        g.expect('STAGE first pid=2')
        g.key('p')
        start = check_frame(g)
        g.key('spc')
        g.key('p')
        time.sleep(.25)
        g.key('p')
        end = check_frame(g, start)
        g.key('p')
        g.key('b')
        g.expect('WALL pid=2')
        time.sleep(.3)
        g.screenshot('build/os/garden-desktop.png')
        frames = int(g.cmd('scene', r'frames=(\d+) background')[1])
        assert frames > end
        g.key('ctrl+f12')
        g.key('q')
        g.expect('KILL pid=2')
        assert free(g) == baseline
        g.cmd('off', 'POWER OFF')
        assert g.p.wait(timeout=4) == 0
    assert disk.read_bytes() == original
print('PASS garden guest/Wasm RGB, palette switch, desktop and Home', start, end)
