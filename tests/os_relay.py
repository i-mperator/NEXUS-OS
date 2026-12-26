"""Verify the guest-compiled puzzle against the SDK, including idle frames."""
from pathlib import Path
import subprocess
import tempfile
import time
import zlib

from guest import Guest
from os_live import check_surface, free
from mkhome import volume
from home import versions


preview = """
import {readProject} from './build/sdk/tools/project.mjs'
import {liveProgram,keys} from './build/sdk/core/live.mjs'
const app=liveProgram(readProject('build/sdk/examples/relay.nex',{library:true}))
for(const event of [0,keys.action,keys.undo,keys.note|(7<<keys.noteShift),keys.enter,keys.action,keys.reset]) {
    const pixels=app.next(event)
    if (!app.waiting) throw Error('Relay did not request input')
    process.stdout.write(pixels)
    const colors=Buffer.alloc(48)
    app.inks.forEach((v,i)=>colors.writeUIntBE(v,i*3,3))
    process.stdout.write(colors)
}
"""
keys = [None, 'spc', 'ctrl+z', '8', 'ret', 'spc', 'r']
frames = subprocess.check_output(['node', '--input-type=module', '-e', preview], timeout=10)
stride = 160*96 + 48
assert len(frames) == len(keys)*stride


def canvas(guest):
    match = guest.cmd('scene', r'frames=(\d+) visible crc=([0-9A-F]{8})')
    return int(match[1]), int(match[2], 16)


def expect_canvas(guest, index, previous):
    frame = frames[index*stride:(index+1)*stride]
    pixels, colors = frame[:-48], frame[-48:]
    expected = zlib.crc32(pixels)
    deadline = time.monotonic() + 4
    while True:
        n, crc = canvas(guest)
        if n > previous:
            break
        assert time.monotonic() < deadline, ('no new frame', index, n)
        time.sleep(.04)
    # A presentation is atomic. Never retry a key or skip a wrong canvas.
    assert n == previous+1, ('unexpected frame', index, n, previous)
    assert crc == expected, ('wrong pixels', index, hex(crc), hex(expected))

    # stage_swap updates the canvas before requesting a desktop repaint.
    # QMP may still see the previous framebuffer until the compositor runs.
    name = ('relay', 'relay-solved')[index] if index < 2 else f'relay-{index}'
    check_surface(guest, pixels, colors, name, settle=3)
    if index < 2:
        time.sleep(.18)
        check_surface(guest, pixels, colors, name)
    assert canvas(guest) == (n, crc), 'idle puzzle kept updating'
    return n


with tempfile.TemporaryDirectory() as tmp:
    disk = Path(tmp) / 'relay.img'
    source = Path('build/sdk/examples/relay.nex').read_bytes()
    disk.write_bytes(volume({'relay.nex': source}))
    with Guest(ram=16, disk=disk) as g:
        baseline = free(g)
        g.move(-471, 127)
        for key in 'ctrl+k r e l a y ret'.split():
            g.key(key)
        g.expect(r'NEXC  relay\.nex  \(n=0, RAM\)')
        g.expect('STAGE first pid=2')
        count = 0
        for index, key in enumerate(keys):
            if key:
                g.key(key, hold=75)
            count = expect_canvas(g, index, count)
        g.key('q')
        g.expect('KILL pid=2')
        assert free(g) == baseline
        size = int(g.cmd('build relay.nex', r'built relay\.elf \((\d+) bytes\)')[1])
        g.expect(r'EXIT pid=\d+ status=0')
        g.cmd('off', 'POWER OFF')
        assert g.p.wait(timeout=4) == 0
    files = versions(disk)['live'].files
    assert files['relay.nex'] == source
    assert files['relay.elf'].startswith(b'\x7fELF') and len(files['relay.elf']) == size <= 8192
print('PASS Relay guest/Wasm RGB, idle, solve, undo, hint, reset and Home', size, 'ELF bytes')
