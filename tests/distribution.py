"""Check hashes, layout and offline rebuilds with no source checkout beside the kits."""
from contextlib import contextmanager
import hashlib
from pathlib import Path
import re
import subprocess
from tempfile import TemporaryDirectory
from zipfile import ZIP_DEFLATED, ZipFile, ZipInfo

from guest import Guest, SerialSession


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


@contextmanager
def trial(command, work):
    with subprocess.Popen(command, cwd=work, stdin=subprocess.PIPE, stdout=subprocess.PIPE) as process:
        try:
            session = SerialSession(process)
            session.expect('READY', timeout=10)
            yield session
            session.cmd('off', 'POWER OFF')
            assert process.wait(timeout=5) == 0
        finally:
            if process.poll() is None:
                process.kill()


def check_project(command, root, work, sdk):
    project = work / 'quarter turn, from SDK.nex.zip'
    run(sdk, 'node', 'nexc', 'examples/main.nex', '--pack', project)
    original = project.read_bytes()
    assert original == (root / 'examples/turn.nex.zip').read_bytes()
    launch = command[:-1] + [project.name]
    with trial(launch, work) as session:
        session.cmd('ls', r'main\.nex')
        session.cmd('build main.nex 6', 'result = 135\n')
        session.expect(r'EXIT pid=\d+ status=0')
        session.cmd('run main.elf 3', 'result = 360\n')
        session.expect(r'EXIT pid=\d+ status=0')
    assert project.read_bytes() == original
    assert not (work / 'main.nex').exists() and not (work / 'compass.nex').exists()

    # A full set of nine sources must fit even at the Home size limits.
    with ZipFile(project, 'w') as archive:
        archive.writestr('a' * 19 + '.nex', b'//' + b'a' * 8190)
        for i in range(8):
            archive.writestr(f'part{i}.nex', b'//' + b'b' * 8190)
    with trial(launch, work) as session:
        session.cmd('ls', r'part7\.nex')

    def rejected():
        result = subprocess.run(launch, cwd=work, capture_output=True, timeout=4)
        assert result.returncode and b'NEXUS trial:' in result.stderr, result
        assert b'Temporary Home.' not in result.stderr and b'Traceback' not in result.stderr

    link = ZipInfo('alias.nex')
    link.create_system = 3
    link.external_attr = 0o120777 << 16
    compressed = ZipInfo('compressed.nex')
    compressed.compress_type = ZIP_DEFLATED
    for entries in [
        [], [('dir/main.nex', b'x')], [('../escape.nex', b'x')],
        [('bad name.nex', b'x')], [('a.nex', b'x'), ('A.nex', b'y')],
        [('a' * 20 + '.nex', b'x')], [('@math.nex', b'x')], [('bad.elf', b'x')],
        [('a.nex', b'x'), ('b.nex', b'\xff')], [('a.nex', b'x' * 8193)],
        [('a.nex', b'\0')], [('a.nex', b'')], [(link, b'main.nex')], [(compressed, b'x')],
        [(f'{i}.nex', b'x') for i in range(10)]
    ]:
        with ZipFile(project, 'w') as archive:
            for name, data in entries:
                archive.writestr(name, data)
        rejected()
    damaged = bytearray(original)
    damaged[original.index(b'bearing')] ^= 1  # Same length, CRC no longer matches.
    for raw in [original[:-5], damaged, b'x' * (96 * 1024 + 1)]:
        project.write_bytes(raw)
        rejected()
    project.unlink()
    project.symlink_to(root / 'examples/turn.nex.zip')
    rejected()
    print('PASS portable project, guest local and ROM imports, malformed project rejection')


def check_home_project(root, work, sdk):
    tools = ['python3', '-B', root / 'tools/home.py']
    disk = root / 'local/turn.img'
    source = root / 'examples/turn.nex.zip'
    original = source.read_bytes()

    def reject(*args):
        result = subprocess.run([*tools, *args], cwd=work, capture_output=True, timeout=5)
        assert result.returncode == 2 and b'Traceback' not in result.stderr, result

    run(work, *tools, 'from-project', source, disk)
    first = work / 'first.nex.zip'
    run(work, *tools, 'to-project', disk, first, 'main.nex', 'compass.nex', '--slot', 'A')
    assert first.read_bytes() == original
    # Change the project from inside the guest, shut down, then read the live slot.
    with trial(['bash', root / 'nexus', '--serial', '--silent', '--home', disk.name], work) as session:
        session.cmd('write half.nex use "main.nex"; fn half(n:u32)->u32{return (turn(n)+90)%360;}',
                    'saved revision')
        session.cmd('write keep.nex fn extra()->u32{return 99;}', 'saved revision')
        session.cmd('write note.txt not part of this project', 'saved revision')
        session.cmd('build half.nex 6', 'result = 225\n')
        session.expect(r'EXIT pid=\d+ status=0')
    before = disk.read_bytes()
    out = work / 'from home.nex.zip'
    names = ['half.nex', 'main.nex', 'compass.nex']
    run(work, *tools, 'to-project', disk, out, *names)
    with ZipFile(out) as archive:
        assert archive.namelist() == ['half.nex', 'compass.nex', 'main.nex']
    result = subprocess.check_output(['node', 'nexc', out, '--run', '6'], cwd=sdk, timeout=8)
    assert result == b'225\n'
    reject('from-project', source, disk)
    reject('to-project', disk, first, *names)
    assert first.read_bytes() == original == source.read_bytes()
    invalid = work / 'invalid.nex.zip'
    for name in ['half.nex', 'missing.nex', 'note.txt', 'half.elf', '../other.nex', '@input.nex']:
        reject('to-project', disk, invalid, 'half.nex', name)
        assert not invalid.exists()
    assert disk.read_bytes() == before
    print('PASS project to writable Home, guest edit, selected export and SDK execution')


def check_trial(root, work, sdk):
    # The caller can be outside the kit and use a filename that would be
    # invalid on Home or in QEMU's comma-separated -drive syntax.
    src = work / 'half moon, copy.nex'
    raw = (root / 'examples/root.nex').read_bytes()
    src.write_bytes(raw)
    (root / 'local').mkdir()
    home = root / 'local/home.img'
    template = root / 'build/home-default.img'
    saved = template.read_bytes()
    home.write_bytes(saved)
    command = ['bash', root / 'nexus', '--serial', '--silent', '--ram', '16', '--try', src.name]
    with trial(command, work) as session:
        session.cmd('ls', r'draft\.nex')
        session.cmd('build draft.nex 1764', 'result = 42\n')
        session.expect(r'EXIT pid=\d+ status=0')
        session.cmd('run draft.elf 1763', 'result = 41\n')
        session.expect(r'EXIT pid=\d+ status=0')

    score = work / 'export, from SDK.nxm'
    run(sdk, 'node', 'nexc', 'examples/orbit.nex', '-o', score, '113')
    content = score.read_bytes()
    assert content.startswith(b'NXM2\n113\n') and len(content) == 537
    with trial(command[:-1] + [score.name], work) as session:
        session.cmd('music now', r'track orbit\.nxm')
        session.cmd('music use draft.nxm', r'MUSIC loaded bpm=113 r1 bars=16 file=draft\.nxm')
        session.cmd('music now', r'track draft\.nxm  album off')
    check_project(command, root, work, sdk)
    assert score.read_bytes() == content
    assert src.read_bytes() == raw
    assert home.read_bytes() == saved == template.read_bytes()
    assert list(home.parent.iterdir()) == [home]
    for flags in [['--demo'], ['--home', 'home.img'], ['--try', src.name]]:
        res = subprocess.run(command + flags, cwd=work, capture_output=True, timeout=4)
        assert res.returncode == 2, (flags, res)
    for invalid in [b'', b'x' * 8193, b'\0', b'\xff']:
        src.write_bytes(invalid)
        res = subprocess.run(command, cwd=work, capture_output=True, timeout=4)
        assert res.returncode and b'NEXUS trial:' in res.stderr
    src.unlink()
    src.symlink_to(home)
    res = subprocess.run(command, cwd=work, capture_output=True, timeout=4)
    assert res.returncode and b'NEXUS trial:' in res.stderr
    assert home.read_bytes() == saved
    print('PASS --try from outside the kit, saved ELF, SDK score, isolated Home and invalid inputs')
    check_home_project(root, work, sdk)
    assert home.read_bytes() == saved == template.read_bytes()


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
    check_trial(system, parent, echo / 'build/sdk')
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
