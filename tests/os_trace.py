"""Replay a changed Home draft, a saved version and native guest filter results."""
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile

from guest import Guest

sys.path.insert(0, 'tools')
from home import versions
from mkhome import volume
from sdk import STAGE


def trace(*args, expected=0):
    command = [sys.executable, 'tools/home_trace.py', image, *args, '--json']
    result = subprocess.run(command, env={**os.environ, 'TMPDIR':str(scratch)},
                            capture_output=True, timeout=12)
    assert result.returncode == expected, (command, result.stderr)
    assert image.read_bytes() == before, 'trace modified the disk'
    assert not list(scratch.iterdir()), 'trace files left behind'
    assert b'unrelated' not in result.stdout and b'private data' not in result.stdout
    if expected == 1:
        assert not result.stdout
        return result.stderr
    assert not result.stderr, result.stderr
    return json.loads(result.stdout)


bounds = '''struct Pair {values:[u16;2]}
fn filter(a:buf,n:u32,b:buf,k:u32)->u32 {
    let pair:Pair=Pair(b,0);
    pair.values[k]=1;
    return 4;
}'''
examples = STAGE / 'examples'
with tempfile.TemporaryDirectory() as tmp:
    image = Path(tmp)/'work.img'
    scratch = Path(tmp)/'private'
    scratch.mkdir()
    sources = {name:(examples/name).read_bytes() for name in ['main.nex','compass.nex','histogram.nex']}
    image.write_bytes(volume({**sources, 'bounds.nex':bounds, 'data':b'private data\0\xff',
                              'unrelated.nex':b'do not compile'}))
    with Guest(ram=16, disk=image, vga='none') as g:
        g.cmd('build main.nex 6', 'result = 135\n')
        g.expect(r'EXIT pid=\d+ status=0')
        g.cmd('filter histogram data counts.bin', r'FILTER done=\d+ bytes=512\n')
        g.expect(r'EXIT pid=\d+ status=0')
        g.cmd('filter bounds.nex data fail.bin 2', 'fault 6 in bounds.nex')
        g.cmd('snapshot start', 'snapshot 1 saved')
        g.cmd('write main.nex fn run(n:u32)->u32{return n+2;}', 'saved revision')
        g.cmd('build main.nex 6', 'result = 8\n')
        g.expect(r'EXIT pid=\d+ status=0')
        g.cmd('off', 'POWER OFF')
        assert g.p.wait(timeout=4) == 0 and 'PANIC' not in g.log
    before = image.read_bytes()
    files = versions(image)['live'].files
    assert 'fail.bin' not in files
    live = trace('main.nex', '--arg', '6')
    assert live['status'] == 'ok' and live['value'] == 8
    saved = trace('main.nex', 'compass.nex', '--slot', '1', '--arg', '6')
    assert saved['status'] == 'ok' and saved['value'] == 135
    assert {s['file'] for s in saved['sites']} == {'main.nex', 'compass.nex'}
    assert b'module unavailable' in trace('main.nex', '--slot', '1', '--arg', '6', expected=1)
    counts = trace('histogram.nex', '--document', 'data')
    assert counts['status'] == 'ok' and counts['bytes'] == len(files['counts.bin']) == 512
    failed = trace('bounds.nex', '--document', 'data', '--arg', '2', expected=2)
    assert failed['status'] == 'trap' and 'bytes' not in failed
    last = failed['steps'][-1]
    site = failed['sites'][last['site']]
    assert (site['file'], site['line'], last['index'], last['length']) == ('bounds.nex',4,2,2)
    assert b'document unavailable' in trace('histogram.nex', '--document', '../work.img', expected=1)
    assert b'unavailable' in trace('main.nex', '--slot', '4', expected=1)

print('PASS read-only Home trace, selected modules, saved version, native result and trap parity')
