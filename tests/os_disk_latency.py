"""A delayed IDE write must not turn a healthy disposable Home read-only."""
from pathlib import Path
import sys
import tempfile

from guest import Guest

sys.path.insert(0, 'tools')
from home import versions
from mkhome import volume

with tempfile.TemporaryDirectory() as work:
    path = Path(work) / 'slow-home.img'
    path.write_bytes(volume({'memo': 'original'}))
    with Guest(disk=path, ram=16, vga='none', home_write_bps=16384) as g:
        for i in range(3):
            g.cmd(f'write memo data{i}', f'saved revision {i + 2}\n', timeout=8)
        g.cmd('off', 'POWER OFF')
        assert g.p.wait(timeout=4) == 0
        assert 'ATA timeout' not in g.log and 'I/O failed' not in g.log
    saved = versions(path)['live']
    assert saved.revision == 4 and saved.files['memo'] == b'data2'
    with Guest(disk=path, ram=16, vga='none') as g:
        g.cmd('cat memo', 'data2')
        g.cmd('off', 'POWER OFF')
        assert g.p.wait(timeout=4) == 0
    print('PASS delayed IDE writes, volume revision and cold remount')
