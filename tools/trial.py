"""Open a source, a score or a flat source project on a temporary Linux Home disk."""
import os
import sys

from mkhome import volume
from sources import checked_text, FILE_LIMIT, read_project, read_regular


def boot(path, args):
    if not hasattr(os, 'memfd_create'):
        raise RuntimeError('--try requires Python with Linux memfd support')
    if path.endswith('.nex.zip'):
        files = read_project(path)
    elif path.endswith(('.nex', '.nxm')):
        name = 'draft.nex' if path.endswith('.nex') else 'draft.nxm'
        files = {name: checked_text(read_regular(path, FILE_LIMIT))}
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
