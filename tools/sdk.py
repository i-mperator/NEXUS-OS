"""Verify the NEX SDK before executing any of its programs. Never fetch dependencies."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
from tempfile import NamedTemporaryFile

ROOT = Path(__file__).resolve().parents[1]
STAGE = ROOT / 'build/sdk'
LOCK = ROOT / 'nex.lock'
LIBRARIES = {'canvas', 'digits', 'input', 'math', 'notes', 'shapes'}


def digest(data):
    return hashlib.sha256(data).hexdigest()


def read_file(root, name):
    path = root / name
    if (path.resolve() != path or not path.is_file()
            or not 0 < path.stat().st_size <= 1024 * 1024):
        raise ValueError(f'Expected a regular SDK file: {name}')
    return path.read_bytes()


def unique_keys(items):
    result = {}
    for key, value in items:
        if key in result:
            raise ValueError(f'Duplicate manifest key: {key}')
        result[key] = value
    return result


def load_lock():
    # An empty JSON value must never have the same meaning as the explicit pin command.
    lock = json.loads(read_file(ROOT, 'nex.lock'), object_pairs_hook=unique_keys)
    if (not isinstance(lock, dict) or set(lock) != {'schema', 'version', 'manifest_sha256'}
            or type(lock['schema']) is not int or lock['schema'] != 1
            or not isinstance(lock['version'], str) or not lock['version']
            or not isinstance(lock['manifest_sha256'], str)
            or not re.fullmatch(r'[0-9a-f]{64}', lock['manifest_sha256'])):
        raise ValueError('Malformed nex.lock. Restore the reviewed lock.')
    return lock


def verify(root, lock, *, pin=False):
    """Read each validated entry once. Only these bytes may enter the stage."""
    if not (root / 'sdk.json').is_file():
        raise ValueError('Missing sdk.json. Set NEX_ROOT to a NEX checkout or an extracted nex-sdk directory.')
    raw = read_file(root, 'sdk.json')
    if not pin and (not isinstance(lock, dict) or lock.get('manifest_sha256') != digest(raw)):
        raise ValueError('NEX manifest differs from nex.lock. Select a matching SDK.')
    spec = json.loads(raw, object_pairs_hook=unique_keys)
    if (not isinstance(spec, dict) or set(spec) != {'schema', 'version', 'files'}
            or type(spec['schema']) is not int or spec['schema'] != 1
            or not isinstance(spec['files'], dict)
            or not isinstance(spec['version'], str) or not spec['version']):
        raise ValueError('Unsupported SDK schema')
    identity = dict(schema=1, version=spec['version'], manifest_sha256=digest(raw))
    if not pin and lock != identity:
        raise ValueError('Incompatible NEX version or lock schema')
    if not {'LICENSE', 'nexc', 'package.json', 'profiles/dsp.nex', 'fixtures/conformance.json'} <= spec['files'].keys():
        raise ValueError('Incomplete SDK manifest')
    roles = {'cli', 'runtime', 'profile', 'tool', 'library', 'example', 'fixture', 'documentation'}
    for name, info in spec['files'].items():
        if (not isinstance(info, dict) or set(info) != {'role', 'size', 'sha256'}
                or not isinstance(info['role'], str) or info['role'] not in roles
                or type(info['size']) is not int or not 0 < info['size'] <= 1024 * 1024
                or not isinstance(info['sha256'], str) or not re.fullmatch(r'[0-9a-f]{64}', info['sha256'])):
            raise ValueError(f'Invalid SDK entry {name}')
    libraries = {f'nexlib/{stem}.nex' for stem in LIBRARIES}
    declared = {name for name, info in spec['files'].items() if info['role'] == 'library'}
    actual = {f'nexlib/{p.name}' for p in (root / 'nexlib').glob('*.nex')}
    if declared != libraries or actual != libraries:
        raise ValueError('Unexpected standard library set or role')
    data = {'sdk.json': raw}
    for name, info in spec['files'].items():
        if (not re.fullmatch(r'[A-Za-z0-9_][A-Za-z0-9._-]*(/[A-Za-z0-9_][A-Za-z0-9._-]*)*', name)
                or name in data or (name.startswith('nexlib/') and name not in libraries)):
            raise ValueError(f'Invalid SDK path {name}')
        payload = read_file(root, name)
        if len(payload) != info['size'] or digest(payload) != info['sha256']:
            raise ValueError(f'NEX SDK integrity check failed for {name}')
        data[name] = payload
    if json.loads(data['package.json'])['version'] != identity['version']:
        raise ValueError('Inconsistent NEX version')
    return identity, data


def write_if_changed(path, data, mode=0o644):
    if path.resolve() != path:
        raise ValueError(f'Refusing to write through a link: {path.name}')
    if (path.is_file() and path.stat().st_size == len(data)
            and path.read_bytes() == data and (path.stat().st_mode & 0o777) == mode):
        return False
    path.parent.mkdir(parents=True, exist_ok=True)
    with NamedTemporaryFile(dir=path.parent, delete=False) as out:
        temp = Path(out.name)
        out.write(data)
    try:
        temp.chmod(mode)
        temp.replace(path)
    finally:
        temp.unlink(missing_ok=True)
    return True


def stage(identity, files):
    if STAGE.resolve() != STAGE:
        raise ValueError('Refusing to stage through a link')
    for path in STAGE.rglob('*'):
        name = path.relative_to(STAGE).as_posix()
        if path.is_symlink() or (not path.is_dir() and name not in files and name != '.verified'):
            raise ValueError(f'Unexpected file in build/sdk: {name}. Use a fresh build directory.')
    changed = False
    for name, data in files.items():
        changed |= write_if_changed(STAGE / name, data, 0o755 if name == 'nexc' else 0o644)
    stamp = STAGE / '.verified'
    if changed:
        stamp.unlink(missing_ok=True)
    write_if_changed(stamp, (identity['manifest_sha256'] + '\n').encode())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('action', choices=['verify', 'stage', 'pin'])
    parser.add_argument('--root', type=Path, default=os.environ.get('NEX_ROOT') or ROOT.parent / 'nex')
    args = parser.parse_args()
    pin = args.action == 'pin'
    identity, files = verify(args.root.resolve(), None if pin else load_lock(), pin=pin)
    if args.action == 'pin':
        write_if_changed(LOCK, (json.dumps(identity, indent=2) + '\n').encode())
    elif args.action == 'stage':
        stage(identity, files)
    if args.action != 'stage':
        print(f"NEX {identity['version']}  sdk.json  {identity['manifest_sha256']}")


if __name__ == '__main__':
    try:
        main()
    except (OSError, ValueError, KeyError, TypeError) as error:
        raise SystemExit(f'SDK: {error}') from None
