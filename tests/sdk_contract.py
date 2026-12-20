"""Check source-independent SDK validation without touching the actual lock or stage."""
from pathlib import Path
import copy
import hashlib
import json
import shutil
import sys
import tempfile
import unittest

sys.path.insert(0, 'tools')
import sdk


class Contract(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name) / 'relocated SDK'
        shutil.copytree(sdk.STAGE, self.root, ignore=shutil.ignore_patterns('.verified'))
        self.lock = json.loads(sdk.LOCK.read_text())
        self.module = self.root / 'nexlib/math.nex'

    def test_invalid_lock_is_never_an_implicit_pin(self):
        with self.assertRaisesRegex(ValueError, 'nex.lock'):
            sdk.verify(self.root, None)
        self.addCleanup(setattr, sdk, 'ROOT', sdk.ROOT)
        sdk.ROOT = self.root
        path = self.root / 'nex.lock'
        raw = json.dumps(self.lock)
        for value in ('null', '[]', '{}', json.dumps({**self.lock, 'schema': True}),
                      '{"schema": 1,' + raw[1:], json.dumps({**self.lock, 'manifest_sha256': 'wrong'})):
            path.write_text(value)
            with self.subTest(value=value), self.assertRaises(ValueError):
                sdk.load_lock()
        path.write_text(raw)
        self.assertEqual(sdk.load_lock(), self.lock)

    def test_invalid_manifest_types_and_roles(self):
        path = self.root / 'sdk.json'
        spec = json.loads(path.read_bytes())
        for entry in ({'role': 'other'}, {'size': True}, {'sha256': None}):
            modified = copy.deepcopy(spec)
            modified['files']['nexc'].update(entry)
            path.write_text(json.dumps(modified))
            with self.subTest(entry=entry), self.assertRaisesRegex(ValueError, 'Invalid SDK entry'):
                sdk.verify(self.root, None, pin=True)
        for schema in (True, 1.0, '1'):
            path.write_text(json.dumps({**spec, 'schema': schema}))
            with self.assertRaisesRegex(ValueError, 'schema'):
                sdk.verify(self.root, None, pin=True)

    def test_external_path_preserves_module_roles(self):
        _, data = sdk.verify(self.root, self.lock)
        self.assertEqual(self.module.read_bytes(), data['nexlib/math.nex'])
        self.assertEqual(json.loads(data['sdk.json'])['files']['nexlib/math.nex']['role'], 'library')

    def test_missing_and_unlisted_modules(self):
        unexpected = self.module.with_name('unlisted.nex')
        self.module.rename(unexpected)
        with self.assertRaisesRegex(ValueError, 'library set'):
            sdk.verify(self.root, self.lock)
        shutil.copyfile(unexpected, self.module)
        with self.assertRaisesRegex(ValueError, 'library set'):
            sdk.verify(self.root, self.lock)
        unexpected.unlink()
        self.module.unlink()
        with self.assertRaisesRegex(ValueError, 'library set'):
            sdk.verify(self.root, self.lock)

    def test_changed_bytes_and_link_rejected(self):
        old = self.module.read_bytes()
        self.module.write_bytes(b'!' + old[1:])
        with self.assertRaisesRegex(ValueError, 'integrity'):
            sdk.verify(self.root, self.lock)
        self.module.unlink()
        self.module.symlink_to(sdk.STAGE / 'nexlib/math.nex')
        with self.assertRaisesRegex(ValueError, 'regular SDK file'):
            sdk.verify(self.root, self.lock)

    def test_stale_lock_and_role_confusion(self):
        lock = copy.copy(self.lock)
        lock['version'] = '0.0.0'
        with self.assertRaisesRegex(ValueError, 'Incompatible'):
            sdk.verify(self.root, lock)
        manifest = self.root / 'sdk.json'
        spec = json.loads(manifest.read_text())
        spec['files']['nexlib/math.nex']['role'] = 'example'
        manifest.write_text(json.dumps(spec))
        with self.assertRaisesRegex(ValueError, 'nex.lock'):
            sdk.verify(self.root, self.lock)
        with self.assertRaisesRegex(ValueError, 'library set'):
            sdk.verify(self.root, None, pin=True)

    def test_duplicate_keys_and_invalid_paths(self):
        manifest = self.root / 'sdk.json'
        original = manifest.read_text()
        manifest.write_text('{"schema": 1,' + original[1:])
        with self.assertRaisesRegex(ValueError, 'Duplicate manifest'):
            sdk.verify(self.root, None, pin=True)
        spec = json.loads(original)
        spec['files']['../outside'] = spec['files']['nexc']
        manifest.write_text(json.dumps(spec))
        with self.assertRaisesRegex(ValueError, 'Invalid SDK path'):
            sdk.verify(self.root, None, pin=True)

    def test_staging_is_incremental_and_preserves_input(self):
        original = sdk.STAGE
        self.addCleanup(setattr, sdk, 'STAGE', original)
        sdk.STAGE = self.root.parent / 'build/sdk'
        identity, files = sdk.verify(self.root, self.lock)
        sdk.stage(identity, files)
        marker = sdk.STAGE / '.verified'
        before = marker.stat().st_mtime_ns
        sdk.stage(identity, files)
        self.assertEqual(marker.stat().st_mtime_ns, before)
        staged = sdk.STAGE / 'nexlib/math.nex'
        staged.write_bytes(b'damaged')
        sdk.stage(identity, files)
        self.assertEqual(staged.read_bytes(), self.module.read_bytes())
        self.assertEqual(marker.read_text().strip(), hashlib.sha256(files['sdk.json']).hexdigest())
        (sdk.STAGE / 'stray').touch()
        with self.assertRaisesRegex(ValueError, 'Unexpected file'):
            sdk.stage(identity, files)


if __name__ == '__main__':
    unittest.main()
