import ctypes as ct, unittest
from pathlib import Path
from tools.host import build
import sys; sys.path.insert(0,str(Path(__file__).resolve().parent)); import settings_nav as N
ROOT=Path(__file__).resolve().parents[1]
class AnalogBypassTests(unittest.TestCase):
 @classmethod
 def setUpClass(cls):
  cls.c=ct.CDLL(str(build(ROOT/'build/analog_bypass_usb.so',ROOT/'tests/slot_editor_host.c',includes=[ROOT/'tests/stubs'],flags=['-DFROST_TEST_USB_MONITOR=1'])))
  cls.c.ge_ana_label.restype=ct.c_char_p
 def setUp(self):
  self.c.ge_init(); self.c.ge_pump(100)
 def select(self):
  c=self.c;c.ge_long_press();N.go_row(c,N.BYPASS);c.ge_press();c.ge_turn(1);c.ge_press();N.leave(c);c.ge_pump(100)
 def test_preference_persists_and_led_uses_ack(self):
  c=self.c
  self.assertEqual(c.ge_ana_pref(),0);self.assertEqual(c.ge_ana_label(),b'DIGITAL')
  self.select();self.assertEqual(c.ge_ana_pref(),1);self.assertEqual(c.ge_ana_ack(),1);self.assertEqual(c.ge_ana_label(),b'TRUE')
  c.ge_reboot();c.ge_pump(100);self.assertEqual(c.ge_ana_pref(),1)
  self.assertEqual(c.ge_ana_indicator(),0)
  c.ge_midi(0x0b,0xb0,0,127);c.ge_pump(15);self.assertEqual(c.ge_ana_indicator(),0)
  c.ge_ana_mock(1,1);c.ge_pump(15);self.assertEqual(c.ge_ana_indicator(),1)
  self.assertEqual(c.ge_led(),0x01020202)
  c.ge_advance(500);self.assertEqual(c.ge_ana_indicator(),0)
  c.ge_pump(15);self.assertEqual(c.ge_ana_indicator(),1)
  c.ge_midi(0x0b,0xb0,0,0);self.assertEqual(c.ge_ana_indicator(),0)
  self.select();self.assertEqual(c.ge_ana_pref(),0);self.assertEqual(c.ge_ana_ack(),0);self.assertEqual(c.ge_ana_indicator(),0)
 def test_unsupported_dsp_fails_closed(self):
  c=self.c;c.ge_ana_mock(0,0);self.select()
  self.assertEqual(c.ge_ana_failed(),1);self.assertEqual(c.ge_ana_indicator(),0)
  c.ge_midi(0x0b,0xb0,0,127);c.ge_pump(50)
  self.assertTrue(c.ge_dsp_global_flags()&2);self.assertEqual(c.ge_ana_indicator(),0)
  self.assertTrue(c.ge_ready())
