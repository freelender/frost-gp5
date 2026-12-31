"""Check that the hand-written C sources follow .clang-format (clang-format 18); --fix formats them.
    python tools/check_format.py            all C files, tracked and new
    python tools/check_format.py --fix a.c  format these files
Set CLANG_FORMAT to use a clang-format that is not on PATH."""
import argparse
import os
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
# Generated data: its generator owns the layout.
EXCLUDED = ('assets/branding/startup_logo.h', 'firmware/controller/boot_logo.h',
            'firmware/controller/factory_bank.h', 'firmware/controller/fx_icons.h', 'tests/fixtures/')


def sources():
    listed = subprocess.check_output(['git', 'ls-files', '--cached', '--others', '--exclude-standard',
                                      '*.c', '*.h', '*.inc'], cwd=ROOT, text=True)
    return [name for name in listed.splitlines() if (ROOT / name).is_file()]


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--fix', action='store_true', help='rewrite the files instead of only checking them')
    parser.add_argument('files', nargs='*', help='default: every C file of the repository')
    args = parser.parse_args()
    tool = os.environ.get('CLANG_FORMAT', 'clang-format')
    try:
        version = subprocess.check_output([tool, '--version'], text=True)
    except OSError:
        sys.exit(f'{tool} not found: install clang-format 18 or set CLANG_FORMAT')
    if not re.search(r'version 18\.', version):
        sys.exit('clang-format 18 is required, found: ' + version.strip())
    names = [Path(name).resolve().relative_to(ROOT).as_posix() for name in args.files] or sources()
    names = [name for name in names if not name.startswith(EXCLUDED)]
    if not names:
        return
    if args.fix:
        # A comment after a closing brace settles only in the second pass.
        for _ in range(2):
            subprocess.run([tool, '-i', *names], cwd=ROOT, check=True)
    if subprocess.run([tool, '--dry-run', '--Werror', *names], cwd=ROOT).returncode:
        sys.exit('Not formatted: run python tools/check_format.py --fix')
    print(f'{len(names)} C files follow .clang-format.')


if __name__ == '__main__':
    main()
