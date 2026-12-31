"""Host compiler helper for Frost's effect and controller fixtures."""
from contextlib import contextmanager
import ctypes as ct
import errno
import filecmp
from functools import lru_cache
import hashlib
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
if os.name == 'nt': import msvcrt
else: import fcntl

ROOT = Path(__file__).resolve().parents[1]
INCLUDE_ROOT = ROOT
CACHE = ROOT/'build/host-cache'
CACHE_LIMIT = 400_000_000     # bytes: about ten versions of every fixture
# On the pedal the controller plays the cabinet and the DSP keeps 8 samples of it. The offline renderer
# (tests/chain_host.c) and the tests of the DSP's own cabinet kernels use the whole 512.
FULL_IR = ('-DFROST_IR_MAX=512', '-DFROST_IR_LOCAL_TAPS=128')

def compiler():
    candidate = os.environ.get('CC') or shutil.which('clang') or shutil.which('gcc')
    if not candidate and os.name == 'nt':
        roots = list(Path('C:/Program Files/Microsoft Visual Studio').glob('*/Community/VC/Tools/Llvm/x64/bin/clang.exe'))
        candidate = str(sorted(roots)[-1]) if roots else None
    if not candidate: raise RuntimeError('set CC to a Clang/GCC compiler')
    return candidate

@lru_cache
def compiler_version(name):
    return subprocess.run([name, '--version'], capture_output=True).stdout

def wait_for_lock(file):
    if os.name != 'nt': return fcntl.flock(file, fcntl.LOCK_EX)
    while True:
        try: return msvcrt.locking(file.fileno(), msvcrt.LK_LOCK, 1)
        except OSError as error:
            if error.errno != errno.EDEADLOCK: raise

@contextmanager
def locked(path):
    with open(path, 'w') as file:
        wait_for_lock(file)
        yield

def replace_with_copy(source, target):
    if target.exists() and filecmp.cmp(source, target, shallow=False): return
    partial = target.with_name(f'{target.name}.{os.getpid()}')
    shutil.copy(source, partial)
    os.replace(partial, target)

def trim_cache():
    """Removes the programs that were used longest ago until the cache fits CACHE_LIMIT."""
    entries = []
    for path in CACHE.iterdir():
        if path.suffix == '.lock': continue
        try: info = path.stat()
        except FileNotFoundError: continue     # another process trimmed it
        entries.append((info.st_mtime_ns, info.st_size, path))
    size = sum(entry[1] for entry in entries)
    for used, length, path in sorted(entries):
        if size <= CACHE_LIMIT: break
        with locked(path.with_suffix('.lock')):
            if path.exists() and path.stat().st_mtime_ns == used: path.unlink()
        size -= length

def compile_directly(command, output):
    return subprocess.run([*command, '-o', str(output)], capture_output=True, text=True)

def compile_cached(command, output):
    command, output = [str(part) for part in command], Path(output)
    if any(tempfile.gettempdir() in part for part in command): return compile_directly(command, output)
    preprocessed = subprocess.run([*(part for part in command if part != '-shared'), '-E'], capture_output=True)
    if preprocessed.returncode: return compile_directly(command, output)
    identity = repr(command).encode()+compiler_version(command[0])+preprocessed.stdout
    cached = CACHE/hashlib.sha256(identity).hexdigest()
    CACHE.mkdir(parents=True, exist_ok=True)
    with locked(cached.with_suffix('.lock')):
        reused = cached.exists()
        if reused: os.utime(cached)     # trim_cache keeps what was used last
        else:
            fresh = cached.with_suffix('.new')
            result = compile_directly(command, fresh)
            if result.returncode: return result
            os.replace(fresh, cached)
        replace_with_copy(cached, output)
    if not reused: trim_cache()
    return subprocess.CompletedProcess(command, 0, '', '')

def build(output=None, source=None, includes=(), flags=()):
    output = Path(output) if output else ROOT/('build/nam_host.dll' if os.name == 'nt' else 'build/nam_host.so')
    output.parent.mkdir(parents=True, exist_ok=True)
    cmd = [compiler(), '-std=c99', '-O2', '-ffp-contract=off', '-Wall', '-Wextra', '-Werror', '-shared']
    if os.name != 'nt': cmd += ['-fPIC']
    cmd += ['-I'+str(p) for p in [*includes, INCLUDE_ROOT]]
    if source is None or Path(source).name == 'chain_host.c': flags = (*FULL_IR, *flags)
    cmd += list(flags)+[str(source or ROOT/'tests/chain_host.c')]
    compile_cached(cmd, output).check_returncode()
    return output

