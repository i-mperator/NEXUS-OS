"""Trace selected NEX sources from a powered-off Home image with the locked host SDK."""
import argparse
from pathlib import Path
import subprocess
import tempfile

from home import Version, versions
from sdk import STAGE, load_lock, verify
from sources import project_bytes


def trace(args):
    chosen = versions(args.image)[args.slot]
    if not isinstance(chosen, Version):
        raise ValueError(f'{args.slot} unavailable ({chosen or "empty"})')
    project = project_bytes(chosen.files, args.names)
    if args.document is not None and args.document not in chosen.files:
        raise ValueError('document unavailable in the selected version')
    if any(value.startswith('--') for value in args.arg):
        raise ValueError('expected a scalar argument')
    if not (STAGE / 'nexc').is_file():
        raise ValueError('run make sdk in the NEXUS OS checkout first')
    verify(STAGE, load_lock())

    # Never mount the image or give its path to the compiler. ZIP imports
    # resolve within this selection or the locked @ library. A document
    # is a separate input, even if its Home name ends in .nex.
    with tempfile.TemporaryDirectory(prefix='nexus-trace-') as tmp:
        directory = Path(tmp)
        entry = directory / 'selection.nex.zip'
        entry.write_bytes(project)
        mode = '--trace' if args.document is None else '--trace-filter'
        command = ['node', STAGE / 'nexc', entry, mode]
        if args.json:
            command.append('--json')
        if args.document is not None:
            data = directory / 'input.bin'
            data.write_bytes(chosen.files[args.document])
            command.append(data)
        return subprocess.run([*command, *args.arg], cwd=directory, timeout=8,
                              stdin=subprocess.DEVNULL).returncode


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('image', type=Path)
    parser.add_argument('names', nargs='+', metavar='NAME', help='entry .nex first, then its local imports')
    parser.add_argument('--slot', default='live', choices=['live', 'A', 'B', '1', '2', '3', '4'])
    parser.add_argument('--arg', action='append', default=[], help='one scalar argument, repeat in order')
    parser.add_argument('--document', metavar='NAME', help='read a Home document for a filter')
    parser.add_argument('--json', action='store_true', help='request the NEX trace as JSON')
    args = parser.parse_args()
    try:
        return trace(args)
    except (OSError, ValueError, subprocess.TimeoutExpired) as error:
        parser.exit(1, f'Home trace: {error}\n')


if __name__ == '__main__':
    raise SystemExit(main())
