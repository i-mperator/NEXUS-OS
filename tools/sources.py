"""Bounded file reads and flat NEX source archives for Home and the launcher."""
from io import BytesIO
import os
from pathlib import Path
import stat
from zipfile import BadZipFile, ZIP_STORED, ZipFile, ZipInfo

from mkhome import valid_name

FILE_LIMIT = 8192
PROJECT_LIMIT = 96 * 1024
MAX_FILES = 9


def read_regular(path, limit):
    path = Path(path)
    if not stat.S_ISREG(path.lstat().st_mode):
        raise ValueError(f'{path} is not a regular file')
    with open(path, 'rb', opener=lambda name, flags: os.open(name, flags | os.O_NOFOLLOW | os.O_NONBLOCK)) as f:
        if not stat.S_ISREG(os.fstat(f.fileno()).st_mode):
            raise ValueError(f'{path} is not a regular file')
        data = f.read(limit + 1)
        if len(data) > limit:
            raise ValueError(f'{path} exceeds {limit} bytes')
        return data


def checked_text(data):
    if not data or len(data) > FILE_LIMIT or b'\0' in data:
        raise ValueError('expected 1 to 8192 UTF-8 bytes with no NUL')
    data.decode('utf-8')
    return data


def project_name(name, seen):
    if (not name.endswith('.nex') or not valid_name(name.encode())
            or name.lower() in seen):
        raise ValueError('expected distinct simple .nex names up to 23 characters')
    seen.add(name.lower())


def read_project(path):
    # Read stored text directly into Home. Never extract paths or decompress
    # input on the host. ZipFile checks the local header and CRC on read.
    raw = read_regular(path, PROJECT_LIMIT)
    files = {}
    seen = set()
    try:
        with ZipFile(BytesIO(raw)) as archive:
            entries = archive.infolist()
            if not 1 <= len(entries) <= MAX_FILES:
                raise ValueError('expected 1 to 9 project files')
            for entry in entries:
                name = entry.filename
                if name != entry.orig_filename:
                    raise ValueError('invalid project file name')
                project_name(name, seen)
                if (entry.compress_type != ZIP_STORED or entry.flag_bits & ~0x800
                        or entry.file_size != entry.compress_size
                        or not 1 <= entry.file_size <= FILE_LIMIT
                        or stat.S_IFMT(entry.external_attr >> 16) not in (0, stat.S_IFREG)
                        or entry.external_attr & 0x10):
                    raise ValueError('expected uncompressed regular source files up to 8192 bytes')
                files[name] = checked_text(archive.read(entry))
    except (BadZipFile, NotImplementedError, EOFError) as error:
        raise ValueError('invalid project ZIP') from error
    return files


def project_bytes(files, names):
    """Export exactly the named sources, never the rest of the disk."""
    if not 1 <= len(names) <= MAX_FILES:
        raise ValueError('choose an entry and up to eight dependencies')
    seen = set()
    buffer = BytesIO()
    with ZipFile(buffer, 'w', allowZip64=False) as archive:
        for name in [names[0], *sorted(names[1:])]:
            project_name(name, seen)
            if name not in files:
                raise ValueError(f'file unavailable: {name}')
            # Match the NEX writer, including DOS time and Unix permissions.
            info = ZipInfo(name, (1980, 1, 1, 0, 0, 0))
            info.create_system = 3
            info.create_version = 20
            info.extract_version = 10
            info.external_attr = 0o100644 << 16
            archive.writestr(info, checked_text(files[name]), compress_type=ZIP_STORED)
    return buffer.getvalue()
