"""Metadata for optional measurements from checkouts and source archives."""
from pathlib import Path
import subprocess


def source_revision():
    """Only attach a revision when this project is a clean Git checkout."""
    if not Path('.git').exists():
        return None

    def git(*args):
        return subprocess.check_output(
            ['git', '--no-optional-locks', *args], text=True,
            stderr=subprocess.DEVNULL, timeout=5).strip()

    try:
        if not git('status', '--porcelain', '--untracked-files=normal'):
            return git('rev-parse', '--verify', 'HEAD')
    except (OSError, subprocess.SubprocessError):
        pass
    return None


def image_labels(paths):
    """Distinguish two build/os.img inputs without recording host directories."""
    if len(set(paths)) != len(paths):
        raise ValueError('Provide distinct image paths')
    if len({p.name for p in paths}) == len(paths):
        return {p: p.name for p in paths}
    return {p: f'{i}-{p.name}' for i, p in enumerate(paths, start=1)}
