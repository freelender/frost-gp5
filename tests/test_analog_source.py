"""Source-integrated review experiment: correct frame/route state with mock MMIO."""
from pathlib import Path
import ctypes as ct
import unittest
from tools.host import build

ROOT=Path(__file__).resolve().parents[1]

class SourceAnalogTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.c=ct.CDLL(str(build(ROOT/'build/analog_source.so',ROOT/'tests/analog_source_host.c')))
    def setUp(self):
        self.c.ana_source_reset()
    def test_bad_requests_cannot_arm(self):
        c=self.c
        for version,token,value,reserved in ((2,10,1,0),(1,0,1,0),(1,10,2,0),(1,10,1,1)):
            c.ana_source_pref(version,token,value,reserved)
            self.assertNotEqual(c.ana_source_reply(3),0)
            self.assertEqual(c.ana_source_reply(4),0)
        c.ana_source_run(2,0,1,0,30)
        self.assertEqual(c.ana_source_phase(),0)
        self.assertEqual(c.ana_source_gpio(4),0)
    def test_route_confirmed_after_drain_and_lease_loss_fails_closed(self):
        c=self.c
        c.ana_source_run(0,0,1,0,1)
        c.ana_source_pref(1,10,1,0)
        self.assertEqual(c.ana_source_reply(4),1)
        c.ana_source_run(2,0,1,0,16)
        self.assertNotEqual(c.ana_source_phase(),2)
        c.ana_source_run(2,0,1,0,1)
        self.assertEqual(c.ana_source_phase(),2)
        c.ana_source_pref(1,11,1,0)
        self.assertEqual(c.ana_source_reply(5),1)
        self.assertEqual(c.ana_source_level(),0)
        self.assertEqual(c.ana_source_gpio(4),1<<30)
        c.ana_source_run(2,0,1,0,1220)
        self.assertEqual(c.ana_source_phase(),0)
        self.assertEqual(c.ana_source_level(),65536)
        c.ana_source_pref(1,12,1,0)
        c.ana_source_run(2,0,1,0,25)
        self.assertEqual(c.ana_source_phase(),0) # no surprise rearm
    def test_quiet_tuner_and_stereo_restore_normal(self):
        c=self.c
        for mode,tuner,link_ok,fault,quiet in ((2,0,1,0,1),(2,1,1,0,0),(3,0,1,0,0),(2,0,0,0,0),(2,0,1,1,0)):
            c.ana_source_reset();c.ana_source_run(0,0,1,0,1);c.ana_source_pref(1,10,1,0)
            c.ana_source_run(2,0,1,0,20)
            self.assertEqual(c.ana_source_phase(),2)
            if quiet:c.ana_source_quiet()
            else:c.ana_source_run(mode,tuner,link_ok,fault,1)
            self.assertNotEqual(c.ana_source_phase(),2)
            self.assertEqual(c.ana_source_gpio(3),1<<30)
