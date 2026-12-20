"""Keep the original ECHO bundle command and share the distribution checks."""
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from release import echo_kit

if __name__ == '__main__':
    echo_kit()
