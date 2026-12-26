"""Open a source, a score or a flat source project on a temporary Linux Home disk."""
from io import BytesIO
import os
import stat
import sys
from zipfile import BadZipFile, ZIP_STORED, ZipFile

from mkhome import valid_name, volume

FILE_LIMIT = 8192
PROJECT_LIMIT = 96 * 1024
MAX_FILES = 9  # entry plus up to eight imported modules


def read_bytes(path, limit):
    flags = os.O_RDONLY | os.O_NONBLOCK | os.O_NOFOLLOW
    fd = os.open(path, flags)
    try:
        if not stat.S_ISREG(os.fstat(fd).st_mode):
            raise ValueError('expected a regular file')
        with os.fdopen(fd, 'rb', closefd=False) as source:
            data = source.read(limit + 1)
    finally:
        os.close(fd)
    if len(data) > limit:
        raise ValueError(f'file exceeds {limit} bytes')
    return data


def checked_text(data):
    if not data or len(data) > FILE_LIMIT or b'\0' in data:
        raise ValueError('expected 1 to 8192 UTF-8 bytes with no NUL')
    data.decode('utf-8')
    return data


def read_project(path):
    # Read stored text directly into Home. Never extract paths or decompress
    # input on the host. ZipFile checks the local header and CRC on read.
    raw = read_bytes(path, PROJECT_LIMIT)
    files = {}
    seen = set()
    try:
        with ZipFile(BytesIO(raw)) as archive:
            entries = archive.infolist()
            if not 1 <= len(entries) <= MAX_FILES:
                raise ValueError('expected 1 to 9 project files')
            for entry in entries:
                name = entry.filename
                if (name != entry.orig_filename or not name.endswith('.nex')
                        or not valid_name(name.encode()) or name.lower() in seen):
                    raise ValueError('expected distinct simple .nex names up to 23 characters')
                if (entry.compress_type != ZIP_STORED or entry.flag_bits & ~0x800
                        or entry.file_size != entry.compress_size
                        or not 1 <= entry.file_size <= FILE_LIMIT
                        or stat.S_IFMT(entry.external_attr >> 16) not in (0, stat.S_IFREG)
                        or entry.external_attr & 0x10):
                    raise ValueError('expected uncompressed regular source files up to 8192 bytes')
                seen.add(name.lower())
                files[name] = checked_text(archive.read(entry))
    except (BadZipFile, NotImplementedError, EOFError) as error:
        raise ValueError('invalid project ZIP') from error
    return files


def boot(path, args):
    if not hasattr(os, 'memfd_create'):
        raise RuntimeError('--try requires Python with Linux memfd support')
    if path.endswith('.nex.zip'):
        files = read_project(path)
    elif path.endswith(('.nex', '.nxm')):
        name = 'draft.nex' if path.endswith('.nex') else 'draft.nxm'
        files = {name: checked_text(read_bytes(path, FILE_LIMIT))}
    else:
        raise ValueError('expected .nex, .nxm or .nex.zip')
    entry = next(iter(files))
    if entry == 'draft.nxm':
        hint = 'Type music use draft.nxm to load the score.'
    else:
        hint = f'Open {entry} in Notes or type build {entry} 0.'
    disk = volume(files)
    # No host paths in QEMU drive options. The kernel discards this volume
    # when QEMU exits, including after an interrupted session.
    fd = os.memfd_create('nexus-trial')
    with os.fdopen(fd, 'wb', closefd=False) as output:
        output.write(disk)
    os.lseek(fd, 0, os.SEEK_SET)
    # QEMU opens the raw device read-only to probe it, then read-write for
    # guest I/O. Both access modes must be available in the same fdset.
    reader = os.open(f'/proc/self/fd/{fd}', os.O_RDONLY)
    os.set_inheritable(reader, True)
    os.set_inheritable(fd, True)
    print('Temporary Home.', hint, file=sys.stderr)
    qemu = 'qemu-system-x86_64'
    os.execvp(qemu, [qemu, '-add-fd', f'fd={reader},set=1', '-add-fd', f'fd={fd},set=1',
                     '-drive', 'file=/dev/fdset/1,if=ide,index=1,format=raw', *args])


if __name__ == '__main__':
    if len(sys.argv) < 2:
        raise SystemExit('Use bash nexus --try FILE.nex, FILE.nxm or FILE.nex.zip')
    try:
        boot(sys.argv[1], sys.argv[2:])
    except OSError as error:
        raise SystemExit(f'NEXUS trial: {error.strerror}') from None
    except (ValueError, RuntimeError) as error:
        raise SystemExit(f'NEXUS trial: {error}') from None
