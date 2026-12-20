"""Check source guides and the contract shared by the OS, SDK and user guide."""
import json
from pathlib import Path
import re
from urllib.parse import unquote, urlsplit

ROOT = Path.cwd()
docs = [*ROOT.glob('*.md'), *(ROOT / 'docs').rglob('*.md'), *(ROOT / '.github').glob('*.md')]
links = 0
for doc in docs:
    body = doc.read_text()
    for href in re.findall(r'\]\(([^) ]+)\)', body):
        url = urlsplit(href)
        if url.scheme:
            assert url.scheme == 'https' and url.netloc and not url.username
            continue
        target = (doc.parent / unquote(url.path)).resolve() if url.path else doc
        assert target.is_relative_to(ROOT) and target.exists(), (doc.name, href)
        assert target.relative_to(ROOT).parts[0] not in ('build', 'local', '.git'), (doc.name, href)
        if url.fragment:
            headings = re.findall(r'^#{1,6}\s+(.+)$', target.read_text(), re.M)
            ids = {re.sub(r'[^\w -]', '', line.lower()).replace(' ', '-') for line in headings}
            assert unquote(url.fragment) in ids, (doc.name, href)
        links += 1
guide = (ROOT / 'docs/NEX.md').read_text()
program = re.search(r'```nex\n([\s\S]*?)```', guide)[1]
assert program == (ROOT / 'build/sdk/examples/root.nex').read_text()
lock = json.loads((ROOT / 'nex.lock').read_text())
package = json.loads((ROOT / 'package.json').read_text())
compat = (ROOT / 'docs/integration.md').read_text()
assert lock['version'] in compat and package['version'] in compat
workflow = (ROOT / '.github/workflows/verify.yml').read_text()
pin = re.search(r'^\s+NEX_REVISION: "([a-f0-9]{40}|[a-f0-9]{64})"$', workflow, re.M)
assert pin and pin[1] in compat, 'Document the pinned NEX commit in docs/integration.md'
for name in ('canvas', 'digits', 'input', 'math', 'notes', 'shapes'):
    assert f'@{name}.nex' in guide
print(f'PASS links in {len(docs)} guides ({links} local references), guest source and compatibility version')
