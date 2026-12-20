"""Verify the locked library bytes in the system image and run NEX's shared vectors."""
import json
from pathlib import Path
import re
import subprocess
import sys
import tempfile

from guest import Guest

sys.path.insert(0, 'tools')
from mkhome import volume
from sdk import load_lock, STAGE, verify

_, payload = verify(STAGE, load_lock())
manifest = json.loads(payload['sdk.json'])
expected = {Path(key).name: payload[key] for key, entry in manifest['files'].items()
            if entry['role'] == 'library'}
records = re.findall(r'\{"([^"]+)",ROM_LIBRARY,(\d+),(\d+),', Path('build/os/rom.inc').read_text())
assert len(records) == len(expected) and {r[0] for r in records} == expected.keys()
with Path('build/os.img').open('rb') as image:
    for name, sector, size in records:
        image.seek(int(sector) * 512)
        assert image.read(int(size)) == expected[name], name

vectors = json.loads(payload['fixtures/conformance.json'])
with tempfile.TemporaryDirectory() as temp:
    root = Path(temp)
    disk = root / 'sdk.img'
    disk.write_bytes(volume({v['file']: payload['examples/' + v['file']] for v in vectors}))
    with Guest(ram=16, vga='none', disk=disk) as guest:
        for spec in vectors:
            src = spec['file']
            wasm = root / 'out.wasm'
            subprocess.run([STAGE / 'nexc', STAGE / 'examples' / src, '-o', wasm],
                           check=True, timeout=5)
            script = """
            const spec = JSON.parse(process.argv[2])
            const mod = new WebAssembly.Module(require('node:fs').readFileSync(process.argv[1]))
            const f = new WebAssembly.Instance(mod).exports[spec.function]
            console.log(JSON.stringify(spec.cases.map(([arg])=>f(arg) >>> 0)))
            """
            host = json.loads(subprocess.check_output(
                ['node', '-e', script, wasm, json.dumps(spec)], timeout=5))
            assert host == [item[1] for item in spec['cases']], src
            for index, (arg, value) in enumerate(spec['cases']):
                cmd = 'build ' + src if index == 0 else 'run ' + Path(src).stem + '.elf'
                guest.cmd(f'{cmd} {arg}', f'result = {value}\n')
                guest.expect(r'EXIT pid=\d+ status=0')
        assert '@math.nex' in guest.log, 'guest did not load the standard library'
        guest.cmd('off', 'POWER OFF')
        assert guest.p.wait(timeout=4) == 0 and 'PANIC' not in guest.log
print(f'PASS {len(expected)} ROM libraries and {sum(len(v["cases"]) for v in vectors)} shared Wasm/guest cases')
