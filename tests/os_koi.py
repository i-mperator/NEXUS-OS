"""Run Koi Pond from ROM and inspect a deterministic sequence through the offer API."""
from pathlib import Path
import struct
import subprocess
import tempfile
import time
import zlib

from guest import Guest
from os_live import check_surface, free
from mkhome import volume
from home import versions

source = Path('build/sdk/examples/koi.nex').read_text()
# Only the disposable copy publishes state or waits. Leave the actual drawing
# routine intact, and drive the six input arguments from a small adapter.
assert source.count('fn draw(') == 1
probe = source.replace('fn draw(', 'fn render(') + '''
fn draw(p:buf,k:u32,t:u32,seed:u32)->u32 {
    let end:u32=render(p,k,t,seed,0,(t*196613)&0xfffffff);
    offer(p,State,4096);
    wait_input();
    return end;
}
'''
host = """
import {readProject} from './build/sdk/tools/project.mjs'
import {liveProgram,keys} from './build/sdk/core/live.mjs'
const frames=Number(process.argv[1])
const app=liveProgram(readProject('build/sdk/examples/koi.nex',{library:true}),frames?0:11)
const events=[0,keys.action,keys.note,keys.enter,keys.note|(7<<keys.noteShift),keys.reset,keys.action]
for(let t=0;t<(frames || events.length);t++) {
    const pixels=app.next(frames ? 0 : events[t],0,frames ? 0 : (t*196613)&0xfffffff)
    if (frames && t!==frames-1) continue
    const colors=Buffer.alloc(48)
    app.inks.forEach((v,i)=>colors.writeUIntBE(v,i*3,3))
    process.stdout.write(pixels)
    process.stdout.write(colors)
    process.stdout.write(Buffer.from(app.state))
}
"""
stride = 160*96 + 48 + 4096

def render(n):
    return subprocess.check_output(['node', '--input-type=module', '-e', host, str(n)], timeout=10)

def compare(g, frame, checksum, screenshot=None):
    assert len(frame) == stride
    pixels = frame[:160*96]
    colors = frame[160*96:-4096]
    assert zlib.crc32(pixels) == int(checksum, 16), checksum
    if screenshot:
        check_surface(g, pixels, colors, screenshot)

def shutdown(g):
    g.cmd('off', 'POWER OFF')
    assert g.p.wait(timeout=4) == 0 and 'PANIC' not in g.log

with tempfile.TemporaryDirectory() as tmp:
    disk = Path(tmp)/'pond.img'
    # Search and wallpaper launch must use the ROM example even if Home
    # already contains a file with the same name.
    original = volume({'koi.nex':'private draft', 'koi.elf':b'keep'})
    disk.write_bytes(original)
    with Guest(ram=16, disk=disk) as g:
        baseline = free(g)
        g.move(-471,127)
        for key in 'ctrl+k k o i ret'.split():
            g.key(key)
        g.expect(r'NEXC  koi\.nex  \(n=0, RAM\)')
        g.expect('STAGE first pid=2')
        g.key('p')
        time.sleep(.16)
        current = g.cmd('scene', r'frames=(\d+) paused crc=([0-9A-F]{8})')
        n = int(current[1])
        assert n > 0
        compare(g, render(n), current[2], 'koi')
        g.key('p')
        g.key('b')
        g.expect('WALL pid=2')
        time.sleep(.35)
        wall = g.cmd('scene', r'frames=(\d+) background crc=([0-9A-F]{8})')
        assert int(wall[1]) > n
        compare(g, render(int(wall[1])), wall[2])
        g.screenshot('build/os/koi-desktop.png')
        g.key('ctrl+f12')
        g.key('q')
        g.expect('KILL pid=2')
        assert free(g) == baseline
        shutdown(g)
    assert disk.read_bytes() == original

    # Save the built-in choice on this throwaway volume, then verify that
    # startup compiles ROM instead of the colliding draft or executable.
    with Guest(ram=16, disk=disk) as g:
        for key in 'ctrl+k k o i spc w a l l p a p e r ret'.split():
            g.key(key)
        g.expect('STAGE first pid=2')
        g.key('f6')
        g.key('ctrl+s')
        g.expect('HOME commit=2\n')
        shutdown(g)
    files = versions(disk)['live'].files
    assert files['desktop.cfg'].endswith(b' koi')
    assert files['koi.nex'] == b'private draft' and files['koi.elf'] == b'keep'
    with Guest(ram=16, disk=disk) as g:
        g.expect('STAGE first pid=2')
        wall = g.cmd('scene', r'frames=(\d+) background crc=([0-9A-F]{8})')
        compare(g, render(int(wall[1])), wall[2])
        shutdown(g)

    disk.write_bytes(volume({'koi.nex':source, 'probe.nex':probe}))
    frames = render(0)
    keys = [None, 'spc', '1', 'ret', '8', 'r', 'spc']
    assert len(frames) == len(keys)*stride
    with Guest(ram=16, disk=disk) as g:
        baseline = free(g)
        g.move(-471,127)
        size = int(g.cmd('build koi.nex', r'built koi\.elf \((\d+) bytes\)')[1])
        g.expect(r'EXIT pid=\d+ status=0')
        pid = g.cmd('build probe.nex 11', r'STAGE first pid=(\d+)')[1]
        for i, key in enumerate(keys):
            if key:
                g.key(key)
            frame = frames[i*stride:(i+1)*stride]
            deadline = time.monotonic() + 3
            while True:
                match = g.cmd('scene', r'frames=(\d+) visible crc=([0-9A-F]{8})')
                count = int(match[1])
                if count == i+1:
                    break
                assert count == i and time.monotonic() < deadline, (i, count)
                time.sleep(.03)
            if i == 1:
                time.sleep(.16)
            compare(g, frame, match[2], 'koi-sunset' if i == 1 else None)
        g.key('ctrl+s')
        g.expect('OFFER saved=export1.bin pid='+pid+' bytes=4096')
        g.key('q')
        g.expect('KILL pid='+pid)
        assert free(g) == baseline
        shutdown(g)
    files = versions(disk)['live'].files
    assert files['koi.nex'] == source.encode()
    assert files['koi.elf'].startswith(b'\x7fELF') and len(files['koi.elf']) == size <= 8192
    assert files['export1.bin'] == frames[-4096:]
    assert struct.unpack_from('<I', files['export1.bin'])[0] == 2
print('PASS Koi Pond ROM, RGB, wallpaper, input, 4096 state bytes and Home', size, 'ELF bytes')
