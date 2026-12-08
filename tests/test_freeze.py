"""FREEZE (effects/freeze, ID 71): HOLD freezes the last 186 ms of the input as a pad; the
dry signal always passes at unity. Host evidence only, no pedal claims."""
import ctypes as ct, json, math, os, sys, unittest
from pathlib import Path
ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
from host import build
FREEZE = 71
FS = 44100
HOLD, RISE, FALL, TONE, LEVEL = range(5)


def sine(f, n, a=.25, start=0):
    return [a * math.sin(2 * math.pi * f * (start + i) / FS) for i in range(n)]


def rms(x):
    return math.sqrt(sum(v * v for v in x) / len(x)) if x else 0.0


class FreezeTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        c = cls.c = ct.CDLL(str(build(ROOT / ('build/freeze_tests.dll' if os.name == 'nt' else 'build/freeze_tests.so'),
                                      ROOT / 'tests/new_effects_host.c')))
        c.ne_set.argtypes = [ct.c_uint, ct.c_float]
        for f in (c.ne_render, c.ne_render_freeze_block):
            f.argtypes = [ct.POINTER(ct.c_float), ct.POINTER(ct.c_float), ct.c_uint]
        c.lib_bound.restype = ct.c_float

    def run_(self, x, block):
        a = (ct.c_float * len(x))(*x); b = (ct.c_float * len(x))()
        (self.c.ne_render_freeze_block if block else self.c.ne_render)(a, b, len(x))
        return list(b)

    def setp(self, **kw):
        for k, v in kw.items():
            self.assertEqual(self.c.ne_set(globals()[k.upper()], v), 1, k)

    def test_registry_workspace_and_catalog(self):
        c = self.c
        self.assertEqual(c.lib_effect_count(), 72)
        self.assertEqual(c.lib_state_bytes(), 120)        # FrostFreeze fits the shared state
        self.assertEqual(c.lib_parameter_count(FREEZE), 6)
        self.assertEqual(c.lib_workspace(FREEZE), 2)      # the delay workspace, as SHIMMER
        self.assertEqual(c.lib_category(FREEZE), 3)       # REVERB
        d = json.loads((ROOT / 'web/effects.json').read_text())
        e = d['effects'][str(FREEZE)]
        self.assertEqual(e['short'], 'FREEZE')
        self.assertEqual([p['name'] for p in e['params']], ['HOLD', 'RISE', 'FALL', 'TONE', 'LEVEL', 'FOOT'])
        self.assertEqual([p['initial'] for p in e['params']], [0, 25, 40, 65, 60, 1])
        self.assertEqual(e['params'][5]['labels'], ['BYPASS', 'LATCH', 'MOMENT'])
        self.assertEqual(e['params'][0]['labels'], ['OFF', 'ON'])
        self.assertIn(FREEZE, d['picker'][3])

    def test_dry_passes_at_unity_with_hold_off(self):
        for block in (False, True):
            self.c.ne_reset(FREEZE)
            x = sine(330, FS // 2)
            y = self.run_(x, block)
            self.assertEqual(y, [float(ct.c_float(v).value) for v in x], block)

    def test_hold_sustains_after_the_input_stops_and_fades_when_released(self):
        for block in (False, True):
            c = self.c
            c.ne_reset(FREEZE)
            self.setp(hold=0, rise=0, fall=30, tone=100, level=100)   # RISE 10 ms; FALL about 100 ms
            n0 = FS // 2
            self.run_(sine(220, n0), block)                           # record
            self.setp(hold=1)
            self.run_(sine(220, FS // 10, start=n0), block)           # freeze while still playing
            held = self.run_([0.0] * FS, block)                       # the input stops: the pad goes on
            self.assertGreater(rms(held[:FS // 4]), .08, block)
            self.assertGreater(rms(held[-FS // 4:]), .08, block)      # still there a second later
            # no clicks while it loops: steps between samples stay near a 220 Hz sine's own
            self.assertLess(max(abs(held[i + 1] - held[i]) for i in range(len(held) - 1)), .05, block)
            self.setp(hold=0)
            fade = self.run_([0.0] * FS, block)                       # released: it fades to nothing
            self.assertGreater(rms(fade[:441]), .02, block)           # FALL, not a cut
            self.assertLess(max(abs(v) for v in fade[-FS // 4:]), 1e-4, block)

    def test_preset_loaded_with_hold_on_does_not_freeze_silence(self):
        c = self.c
        c.ne_reset(FREEZE)
        self.setp(hold=1, rise=0, level=100)
        x = sine(330, FS // 2)
        self.assertEqual(self.run_(x, True), [float(ct.c_float(v).value) for v in x])

    def test_hold_again_while_fading_crossfades_without_a_jump(self):
        c = self.c
        c.ne_reset(FREEZE)
        self.setp(hold=0, rise=0, fall=100, tone=100, level=100)      # FALL 4 s: still loud when HOLD returns
        self.run_(sine(220, FS // 2), True)
        self.setp(hold=1); self.run_(sine(220, FS // 10, start=FS // 2), True)
        self.setp(hold=0); self.run_(sine(330, FS // 2, start=0), True)   # a new note recorded while the first fades
        self.setp(hold=1)
        y = self.run_([0.0] * (FS // 2), True)
        self.assertLess(max(abs(y[i + 1] - y[i]) for i in range(len(y) - 1)), .06)
        self.assertGreater(rms(y[-FS // 8:]), .05)


if __name__ == '__main__':
    unittest.main()
