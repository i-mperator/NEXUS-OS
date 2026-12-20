"""Check hashes, layout and offline rebuilds with no source checkout beside the kits."""
import hashlib
from pathlib import Path
import re
import subprocess
from tempfile import TemporaryDirectory
from zipfile import ZipFile

from guest import Guest


def run(root, *command):
    subprocess.run(command, cwd=root, check=True, timeout=90)


def unpack(name, prefix, parent):
    with ZipFile(f'build/{name}.zip') as archive:
        names = archive.namelist()
        assert len(names) == len(set(names))
        for filename in names:
            p = Path(filename)
            assert p.parts[0] == prefix and not {'..', 'local', '.git', '__pycache__'} & set(p.parts)
            assert p.as_posix() == filename
        archive.extractall(parent)
    root = parent / prefix
    listed = set()
    for line in (root / 'SHA256SUMS').read_text().splitlines():
        digest, entry = line.split('  ', 1)
        assert entry not in listed and f'{prefix}/{entry}' in names
        listed.add(entry)
        assert hashlib.sha256((root / entry).read_bytes()).hexdigest() == digest, entry
    assert {f.relative_to(root).as_posix() for f in root.rglob('*') if f.is_file()} == listed | {'SHA256SUMS'}
    assert {'LICENSE', 'README.md', 'nex.lock'} <= listed
    for doc in root.rglob('*.md'):
        for link in re.findall(r'\]\(([^) ]+)\)', doc.read_text()):
            if link.startswith(('https://', '#')):
                continue
            target = (doc.parent / link.split('#')[0]).resolve()
            assert target.is_relative_to(root) and target.exists(), (doc.name, link)
    return root


with TemporaryDirectory() as work:
    parent = Path(work)
    system = unpack('NEXUS-OS', 'NEXUS', parent)
    echo = unpack('NEXUS-ECHO', 'NEXUS-ECHO', parent)
    assert (system / 'os/assets/FONT-LICENSE.txt').is_file()
    assert not (system / 'Makefile').exists()
    assert len(list((system / 'nexlib').glob('*.nex'))) == 6
    run(system, 'python3', 'tools/mkhome.py', 'fresh.img')
    assert (system / 'fresh.img').read_bytes() == (system / 'build/home-default.img').read_bytes()
    # Boot the shipped disk with a disposable copy of the exact template.
    guide = (system / 'docs/NEX.md').read_text()
    example = re.search(r'`(write root\.nex [^`]+)`', guide)[1]
    with Guest(image=system / 'build/os.img', disk=system / 'fresh.img', ram=16, vga='none') as g:
        g.cmd('build fib.nex 10', 'result = 55\n')
        g.expect(r'EXIT pid=\d+ status=0')
        g.cmd('run fib.elf 12', 'result = 144\n')
        g.expect(r'EXIT pid=\d+ status=0')
        g.cmd(example, 'saved revision')
        g.cmd('build root.nex 1764', 'result = 42\n')
        g.expect(r'EXIT pid=\d+ status=0')
        g.cmd('run root.elf 1763', 'result = 41\n')
        g.expect(r'EXIT pid=\d+ status=0')
        g.cmd('off', 'POWER OFF')
        assert g.p.wait(timeout=4) == 0
    print('PASS portable guest guide, Fibonacci and @math import')
    assert not (echo / 'os').exists() and not list((echo / 'tests').glob('os_*'))
    run(echo, 'make', '-n', '-j1', 'all')
    run(echo, 'node', 'nexc', 'examples/fib.nex', '-o', 'build/fib.wasm')
    assert (echo / 'build/fib.wasm').read_bytes()[:4] == b'\0asm'
    # Extraction deliberately clears executable mode. Rebuild ECHO without chmod or a sibling SDK.
    original = {name: (echo / name).read_bytes() for name in
                ('ECHO.html', 'build/nexus.img', 'build/signal.img', 'build/echo.wasm', 'build/lens.elf')}
    for name in original:
        (echo / name).unlink()
    run(echo, 'make', '-s', '-j1', 'test')
    for name, data in original.items():
        assert data == (echo / name).read_bytes(), name
    print('PASS archive contents, checksums, offline links, Home template and isolated ECHO rebuild')
