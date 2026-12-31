"""The compiled-fixture cache stays under its limit, and the test runner takes the usual test names."""
import os
from pathlib import Path
import sys
import tempfile
import unittest
from unittest import mock
ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT/'tools'))
import host
import run_tests

class HostCache(unittest.TestCase):
    def trimmed(self, limit):
        with tempfile.TemporaryDirectory() as folder, mock.patch.multiple(host, CACHE=Path(folder), CACHE_LIMIT=limit):
            for age, name in enumerate(('new', 'middle', 'old')):
                (host.CACHE/name).write_bytes(bytes(100)); os.utime(host.CACHE/name, (1000-age, 1000-age))
                (host.CACHE/(name+'.lock')).touch()
            host.trim_cache()
            return sorted(path.name for path in host.CACHE.iterdir() if path.suffix != '.lock')
    def test_trim_removes_what_was_used_longest_ago(self):
        self.assertEqual(self.trimmed(300), ['middle', 'new', 'old'])
        self.assertEqual(self.trimmed(299), ['middle', 'new'])
        self.assertEqual(self.trimmed(100), ['new'])
    def test_reuse_counts_as_use(self):
        (ROOT/'build').mkdir(exist_ok=True)
        with tempfile.TemporaryDirectory(dir=ROOT/'build') as folder, mock.patch.object(host, 'CACHE', Path(folder)/'cache'), \
             mock.patch.object(host.tempfile, 'gettempdir', return_value='no temporary folder'):
            source = Path(folder)/'one.c'; source.write_text('int main(void) { return 0; }\n')
            command = [host.compiler(), str(source)]; output = Path(folder)/'one.exe'
            self.assertEqual(host.compile_cached(command, output).returncode, 0)
            cached, = [path for path in host.CACHE.iterdir() if not path.suffix]
            os.utime(cached, (1000, 1000))
            self.assertEqual(host.compile_cached(command, output).returncode, 0)
            self.assertGreater(cached.stat().st_mtime, 1000)

class TestNames(unittest.TestCase):
    def test_usual_spellings(self):
        for name in ('test_delay', 'test_delay.py', 'tests.test_delay', 'tests/test_delay.py', 'tests\\test_delay.py'):
            self.assertEqual(run_tests.test_files([name]), [ROOT/'tests/test_delay.py'])
    def test_unknown_name_is_reported(self):
        with self.assertRaisesRegex(SystemExit, 'No such test file: test_nope'): run_tests.test_files(['test_delay', 'test_nope'])

if __name__ == '__main__': unittest.main()
