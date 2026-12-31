"""Bounded state machine and fail-closed diagnostic build helpers."""
import ctypes as ct
import sys
import unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/"tools"))
from host import build
from build_analog_experiment import patch_dsp, patch_drop_margin, thumb_bl, require_legacy_eq_header

class AnalogRouteTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.c=ct.CDLL(str(build(ROOT/"build/analog_route.so",ROOT/"tests/analog_route_host.c")))
    def setUp(self):
        self.c.ar_reset()
    def test_silent_drain_before_switch_and_return(self):
        c=self.c
        self.assertEqual(c.ar_phase(),0)
        c.ar_step(c.ar_want(1,1),0)
        self.assertEqual(c.ar_phase(),1)
        for _ in range(15):self.assertEqual(c.ar_step(1,1),0)
        c.ar_step(1,0) # an audible/late block resets the silent run
        for _ in range(15):self.assertEqual(c.ar_step(1,1),0)
        self.assertEqual(c.ar_step(1,1),1)
        self.assertEqual(c.ar_phase(),2)
        self.assertEqual(c.ar_step(0,1),2)
        self.assertEqual(c.ar_phase(),3)
        for _ in range(16):c.ar_step(0,1)
        self.assertEqual(c.ar_phase(),0)
    def test_cancel_and_ineligible_route_need_fresh_request(self):
        c=self.c
        c.ar_step(c.ar_want(1,1),1);c.ar_step(c.ar_want(1,0),1)
        self.assertEqual(c.ar_phase(),0)
        self.assertTrue(c.ar_blocked());self.assertFalse(c.ar_want(1,1))
        self.assertFalse(c.ar_want(0,1));self.assertTrue(c.ar_want(1,1))
    def test_loader_inhibits_active_analog(self):
        c=self.c;c.ar_step(c.ar_want(1,1),1)
        for _ in range(16):c.ar_step(1,1)
        self.assertEqual(c.ar_phase(),2)
        self.assertEqual(c.ar_force(),2);self.assertTrue(c.ar_blocked())
        self.assertEqual(c.ar_phase(),3);self.assertTrue(c.ar_mute(0))
    def test_experiment_rejects_unrecognized_binaries(self):
        with self.assertRaises(ValueError):patch_dsp(b"",b"",b"",{})
        with self.assertRaises(ValueError):patch_dsp(bytes(49992),bytes(348200),b"invalid",{})
        with self.assertRaises(ValueError):patch_drop_margin(bytes(348200))
        self.assertEqual(thumb_bl(0x9598,0x51a60).hex(),"48f062fa")
        with self.assertRaises(ValueError):thumb_bl(0,0x10000000)
        with self.assertRaises(ValueError):thumb_bl(0,5)

    def test_pinned_experiment_refuses_current_eq_protocol(self):
        with self.assertRaisesRegex(ValueError,"newer EQ controller"):
            require_legacy_eq_header((ROOT/'firmware/protocol/global_wire.h').read_bytes())
        require_legacy_eq_header(b"#define FROST_GLOBAL_EQ_COMMAND 0x7f50u")
