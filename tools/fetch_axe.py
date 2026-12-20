"""Download the optional UI audit dependency and verify it before use."""
from hashlib import sha256
from pathlib import Path
from urllib.request import urlopen

URL = 'https://cdn.jsdelivr.net/npm/axe-core@4.13.0/axe.min.js'
EXPECTED = 'c24f097bd2f451d4f933e8bc7d8d539f8672a2ebcb5cc9f9f3eec8ca9470a0c1'
dest = Path('build/axe.js')
dest.parent.mkdir(exist_ok=True)
if dest.is_symlink():
    raise SystemExit('Refusing to overwrite a link at build/axe.js')
if dest.exists() and sha256(dest.read_bytes()).hexdigest() != EXPECTED:
    raise SystemExit('Unexpected build/axe.js. Inspect or move the file before downloading.')
if not dest.exists():
    with urlopen(URL, timeout=20) as response:
        data = response.read(1024 * 1024)
    if sha256(data).hexdigest() != EXPECTED:
        raise SystemExit('Unexpected axe-core digest')
    with dest.open('xb') as handle:
        handle.write(data)
print('Verified axe-core 4.13.0')
