"""Pass one text file to the guest on an anonymous Linux Home disk."""
import os
import stat
import sys

from mkhome import volume


def read_text(path):
    flags = os.O_RDONLY | os.O_NONBLOCK | os.O_NOFOLLOW
    fd = os.open(path, flags)
    try:
        if not stat.S_ISREG(os.fstat(fd).st_mode):
            raise ValueError('expected a regular file')
        with os.fdopen(fd, 'rb', closefd=False) as source:
            data = source.read(8193)
    finally:
        os.close(fd)
    if not data or len(data) > 8192 or b'\0' in data:
        raise ValueError('expected 1 to 8192 UTF-8 bytes with no NUL')
    data.decode('utf-8')
    return data


def boot(path, args):
    if not hasattr(os, 'memfd_create'):
        raise RuntimeError('--try requires Python with Linux memfd support')
    if path.endswith('.nex'):
        name = 'draft.nex'
        hint = 'Open draft.nex in Notes or type build draft.nex 0.'
    elif path.endswith('.nxm'):
        name = 'draft.nxm'
        hint = 'Type music use draft.nxm to load the score.'
    else:
        raise ValueError('expected .nex or .nxm')
    disk = volume({name: read_text(path)})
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
        raise SystemExit('Use bash nexus --try FILE.nex or FILE.nxm')
    try:
        boot(sys.argv[1], sys.argv[2:])
    except (OSError, ValueError, RuntimeError) as error:
        raise SystemExit(f'NEXUS trial: {error}') from None
