"""Run the host tests side by side, one process per test file."""
import argparse
from concurrent.futures import ThreadPoolExecutor, as_completed
import os
from pathlib import Path
import re
import subprocess
import sys
import time

ROOT = Path(__file__).resolve().parents[1]

def test_files(names):
    if names: files = [ROOT/'tests'/(re.split(r'[./\\]', name.removesuffix('.py'))[-1]+'.py') for name in names]
    else: files = list((ROOT/'tests').glob('test_*.py'))
    missing = [file.stem for file in files if not file.exists()]
    if missing: sys.exit('No such test file: '+', '.join(missing))
    return sorted(files, key=lambda file: file.stat().st_size, reverse=True)

def run_file(file):
    command = [sys.executable, '-m', 'unittest', 'discover', '-s', 'tests', '-p', file.name]
    return subprocess.run(command, cwd=ROOT, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors='replace')

def count(pattern, text):
    return sum(int(number) for number in re.findall(pattern, text, re.MULTILINE))

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('names', nargs='*', help='test files, such as test_delay (default: all)')
    parser.add_argument('-j', '--jobs', type=int, default=os.cpu_count(), help='files at the same time (default: %(default)s)')
    options = parser.parse_args()
    files = test_files(options.names)
    started = time.monotonic()
    ran = skipped = 0
    failed = []
    with ThreadPoolExecutor(options.jobs) as pool:
        runs = {pool.submit(run_file, file): file.stem for file in files}
        for done in as_completed(runs):
            name, result = runs[done], done.result()
            ran += count(r'^Ran (\d+) tests?', result.stdout)
            skipped += count(r'^(?:OK|FAILED) \(.*?skipped=(\d+)', result.stdout)
            if result.returncode == 0: continue
            failed.append(name)
            print(f'{name}\n{result.stdout}', flush=True)
    print(f'{ran} tests in {len(runs)} files, {skipped} skipped, {time.monotonic()-started:.0f} s')
    if failed: sys.exit('Failed: '+', '.join(sorted(failed)))

if __name__ == '__main__': main()
