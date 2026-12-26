"""Build the two offline kits from explicit file lists and the verified SDK."""
import hashlib
import json
from pathlib import Path, PurePosixPath
import re
import subprocess
from tempfile import NamedTemporaryFile, TemporaryDirectory
from zipfile import ZipFile, ZipInfo, ZIP_DEFLATED

from sdk import load_lock, ROOT, STAGE, verify


def source(name):
    path = ROOT / name
    if path.resolve() != path or not path.is_file():
        raise ValueError(f'Bad distribution input {name}')
    return path.read_bytes()


def collect(names):
    return {name: source(name) for name in names}


def package(stem, prefix, files, executable):
    if 'SHA256SUMS' in files or not executable <= set(files):
        raise ValueError('Invalid package layout')
    for name in files:
        path = PurePosixPath(name)
        if (not path.parts or path.is_absolute() or path.as_posix() != name
                or '..' in path.parts or path.parts[0] in ('local', '.git')):
            raise ValueError(f'Unsafe output path {name}')
    files['SHA256SUMS'] = ''.join(
        f'{hashlib.sha256(files[name]).hexdigest()}  {name}\n' for name in sorted(files)
    ).encode()
    dest = ROOT / 'build' / (stem + '.zip')
    with NamedTemporaryFile(dir=dest.parent, delete=False) as handle:
        temp = Path(handle.name)
    try:
        with ZipFile(temp, 'w') as archive:
            for name in sorted(files):
                info = ZipInfo(f'{prefix}/{name}', (1980, 1, 1, 0, 0, 0))
                info.create_system = 3
                info.external_attr = (0o100755 if name in executable else 0o100644) << 16
                archive.writestr(info, files[name], compress_type=ZIP_DEFLATED)
        with ZipFile(temp) as archive:
            if len(archive.infolist()) != len(files) or archive.testzip() is not None:
                raise ValueError('ZIP verification failed')
        temp.replace(dest)
    finally:
        temp.unlink(missing_ok=True)
    print(f'{dest.name}  {len(files)} entries  SHA-256 {hashlib.sha256(dest.read_bytes()).hexdigest()}')


def verify_rom(image, libraries):
    index = source('build/os/rom.inc').decode()
    rows = re.findall(r'\{"([^"]+)",ROM_LIBRARY,(\d+),(\d+),', index)
    if len(rows) != len(libraries) or {r[0] for r in rows} != libraries.keys():
        raise ValueError('Wrong set of libraries in the ROM index')
    for name, sector, length in rows:
        start = int(sector) * 512
        if image[start:start + int(length)] != libraries[name]:
            raise ValueError(f'Stale library in boot image: {name}')


def system_kit():
    _, sdk = verify(STAGE, load_lock())
    files = collect([
        'LICENSE', 'THIRD_PARTY.md', 'nex.lock', 'nexus', 'os/assets/FONT-LICENSE.txt',
        'build/os.img', 'build/home-default.img', 'tools/home.py', 'tools/mkhome.py',
        'tools/sources.py', 'tools/trial.py',
        'build/Vitrazh.html', 'build/NEXUS-Home.html', 'build/NEXUS-Lake.gif', 'build/home.nxv',
        'ECHO.html', 'examples/dunes.nex', 'examples/harp.nex', 'examples/harmony.nex',
        'examples/perseids.txt', 'examples/glass.nex', 'examples/haven.nex',
        'examples/homeward.nex', 'examples/beacons.nex', 'examples/pulse.nex',
    ])
    files['README.md'] = source('tools/templates/portable.md.in')
    files['docs/OS.md'] = source('docs/OS.md')
    files['docs/NEX.md'] = source('docs/NEX.md')
    files['os/dsp.nex'] = sdk['profiles/dsp.nex']
    if files['LICENSE'] != sdk['LICENSE']:
        files['NEX-LICENSE'] = sdk['LICENSE']
    libraries = {}
    for name, entry in json.loads(sdk['sdk.json'])['files'].items():
        if entry['role'] in ('example', 'library'):
            if name in files:
                raise ValueError(f'Duplicate example: {name}')
            files[name] = sdk[name]
            if entry['role'] == 'library':
                libraries[Path(name).name] = sdk[name]
    verify_rom(files['build/os.img'], libraries)
    # Build this small example with the verified compiler so a portable
    # installation can try a project without Node or a second checkout.
    with TemporaryDirectory() as temp:
        archive = Path(temp) / 'turn.nex.zip'
        subprocess.run(['node', 'nexc', 'examples/main.nex', '--pack', archive],
                       cwd=STAGE, check=True, timeout=10, stdout=subprocess.DEVNULL)
        files['examples/turn.nex.zip'] = archive.read_bytes()
    package('NEXUS-OS', 'NEXUS', files, {'nexus'})


def echo_kit():
    _, sdk = verify(STAGE, load_lock())
    files = collect([
        'LICENSE', 'nex.lock', 'tools/sdk.py', 'ECHO.html',
        'build/nexus.img', 'build/signal.img', 'build/saturn.echo', 'build/signal.echo',
        'build/echo.wasm', 'build/lens.elf', 'examples/echo.nex', 'examples/signal.json',
        'examples/conflict.json', 'kernel/boot.S', 'kernel/layout.ld', 'kernel/main.c',
        'lab/echo.mk', 'lab/art.mjs', 'lab/bench.c', 'lab/bench.mjs', 'lab/build.mjs',
        'lab/compose.mjs', 'lab/contracts.mjs', 'lab/field.mjs', 'lab/score.mjs',
        'studio/app.mjs', 'studio/index.html', 'studio/pack.mjs', 'studio/theme.css',
        'tests/boot.py', 'tests/field.mjs', 'tests/score.mjs',
    ])
    files.update({'build/sdk/' + name: data for name, data in sdk.items()})
    files['examples/fib.nex'] = sdk['examples/fib.nex']
    files['Makefile'] = source('lab/standalone.mk')
    files['nexc'] = source('lab/kit-nexc.js')
    files['README.md'] = source('tools/templates/echo-kit.md.in')
    package('NEXUS-ECHO', 'NEXUS-ECHO', files, {'nexc', 'build/lens.elf', 'build/sdk/nexc'})


if __name__ == '__main__':
    system_kit()
