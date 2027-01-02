"""ANA4 real foot-switch gestures, settings, simulated DSP and flash."""
import ctypes as ct, unittest, os
from pathlib import Path
from tools.host import build
import settings_nav as N
ROOT=Path(__file__).resolve().parents[1]
class OnboardBypassTests(unittest.TestCase):
 usb=False
 @classmethod
 def setUpClass(cls):
  usb=cls.usb
  cls.c=ct.CDLL(str(build(ROOT/('build/onboard_bypass_usb.so' if usb else 'build/onboard_bypass.so'),ROOT/'tests/slot_editor_host.c',includes=[ROOT/'tests/stubs'],flags=['-DFROST_TEST_USB_MONITOR=1'] if usb else [])))
  cls.c.ge_footswitch_label.restype=ct.c_char_p
  cls.c.ge_hold_label.restype=ct.c_char_p
 def setUp(self):
  self.c.ge_init(); self.c.ge_pump(100);self.c.ge_paint()
 def settle(self):self.c.ge_pump(50);self.c.ge_paint()
 def mode(self,home=None,analog=False,hold_back=False,tap=False):
  c=self.c;c.ge_long_press()
  if hold_back:N.set_value(c,N.HOLD,1)
  if tap:N.set_value(c,N.TAP_TEMPO,1)
  if home is not None:N.set_value(c,N.HOME,home)
  N.set_value(c,N.FOOTSWITCH,1 if home==1 else 3)
  if analog:N.set_value(c,N.BYPASS,1)
  self.assertEqual(c.ge_footswitch_label(),b'BYPASS')
  self.assertEqual(c.ge_hold_label(),b'TUNER')
  N.leave(c);self.settle()
 def states(self):return [self.c.ge_enabled(i) for i in range(9)]
 def assert_digital(self):
  c=self.c;self.assertEqual(c.ge_midi_bypass(),1);self.assertEqual(c.ge_dsp_global_flags()&2,2);self.assertEqual(c.ge_bypass_status(),2);self.assertEqual(c.ge_led(),0x01000200)
 def assert_off(self):
  c=self.c;self.assertEqual(c.ge_midi_bypass(),0);self.assertEqual(c.ge_dsp_global_flags()&2,0);self.assertEqual(c.ge_bypass_status(),0)
 def test_single_tap_and_release_no_effect_edits(self):
  c=self.c;self.mode();before=self.states()
  c.ge_foot_edge(1,60);self.assertEqual(c.ge_midi_bypass(),0)
  c.ge_foot_edge(0,60);self.settle();self.assert_digital();self.assertEqual(before,self.states())
  c.ge_foot();self.settle();self.assert_off();self.assertEqual(before,self.states())
 def test_hold_tuner_from_digital_and_processed_no_toggle(self):
  c=self.c;self.mode(hold_back=True,tap=True)
  self.assertEqual(c.ge_set_hold(),1) # saved preference retained but overridden in BYPASS
  for bypass in (0,1):
   if bypass:c.ge_foot();self.settle()
   c.ge_foot_hold();self.settle();self.assertEqual(c.ge_view(),14)
   self.assertEqual(c.ge_midi_bypass(),bypass)
   c.ge_foot();self.settle();self.assertEqual(c.ge_view(),0)
   self.assertEqual(c.ge_midi_bypass(),bypass)
 def test_modes_on_all_home_views_and_menu_back(self):
  c=self.c;self.mode(home=1)
  self.assertEqual(c.ge_view(),13)
  self.assertEqual(c.ge_ctl_mode(),3)
  for v in (0,12,13,15):
   c.ge_bypass_home(v);c.ge_foot();self.settle();self.assert_digital()
   c.ge_foot();self.settle();self.assert_off()
  c.ge_bypass_home(13);c.ge_long_press()
  c.ge_foot();self.assertEqual(c.ge_midi_bypass(),0)
 def test_true_uses_same_ack_and_white_led(self):
  c=self.c;self.mode(analog=True)
  c.ge_foot();self.settle();self.assert_digital()
  c.ge_ana_mock(1,1);self.settle()
  self.assertEqual(c.ge_bypass_status(),3);self.assertEqual(c.ge_led(),0x01020202)
  c.ge_foot();self.settle();self.assert_off()
 def test_external_midi_and_onboard_share_state(self):
  c=self.c;self.mode()
  c.ge_midi(11,176,0,127);self.settle();self.assert_digital()
  c.ge_foot();self.settle();self.assert_off()
  c.ge_foot();self.settle();self.assert_digital()
  c.ge_midi(11,176,0,0);self.settle();self.assert_off()
 def test_mode_saves_and_bypass_never_starts_engaged(self):
  c=self.c;self.mode(analog=True);self.assertEqual(c.ge_bypass_glb_byte(51)&2,2)
  self.assertEqual(c.ge_bypass_glb_byte(21),0);self.assertEqual(c.ge_bypass_glb_byte(29),0)
  c.ge_foot();self.settle();c.ge_reboot();self.settle()
  self.assertEqual(c.ge_ctl_mode(),3);self.assertEqual(c.ge_ana_pref(),1);self.assert_off()
 def test_release_bounce_and_hold_without_draw(self):
  c=self.c;self.mode()
  for down,ms in [(1,60),(0,3),(1,3),(0,3),(1,3),(0,80)]:c.ge_foot_edge(down,ms)
  self.settle();self.assert_digital()
  c.ge_foot_edge(1,60);c.ge_foot_edge(0,800);self.settle()
  self.assertEqual(c.ge_view(),14);self.assertEqual(c.ge_midi_bypass(),1)
 def test_stomp_options_and_previous_hold_restored(self):
  c=self.c;self.mode(home=1,hold_back=True)
  c.ge_long_press();N.set_value(c,N.FOOTSWITCH,1)
  self.assertEqual(c.ge_footswitch_label(),b'SELECTED');self.assertEqual(c.ge_hold_label(),b'BACK')
  N.leave(c);self.settle();self.assertEqual(c.ge_ctl_mode(),0)
  before=self.states();i=c.ge_selected();c.ge_foot();self.settle()
  self.assertEqual(c.ge_midi_bypass(),0);self.assertEqual(self.states(),[v^(j==i) for j,v in enumerate(before)])

 def test_absolute_midi_noop_after_onboard_override(self):
  c=self.c;self.mode()
  c.ge_midi(11,176,0,127);self.settle();self.assert_digital()
  c.ge_foot();self.settle();self.assert_off()
  # Chocolate Plus's next fixed "off" message must remain idempotent.
  c.ge_midi(11,176,0,0);self.settle();self.assert_off()
  c.ge_midi(11,176,0,127);self.settle();self.assert_digital()
 def test_tuner_from_acknowledged_analog_bypass(self):
  c=self.c;self.mode(analog=True);c.ge_foot();self.settle()
  c.ge_ana_mock(1,1);self.settle();self.assertEqual(c.ge_bypass_status(),3)
  c.ge_foot_hold();self.settle()
  # DSP actual tuner state and acknowledgement; analog output mock represents
  # the unchanged extension's hardware route being forced back for tuner.
  c.ge_ana_mock(1,0);self.settle()
  self.assertEqual((c.ge_view(),c.ge_tuner(3),c.ge_tuner(6),c.ge_midi_bypass()),(14,1,1,1))
  self.assertEqual(c.ge_bypass_status(),0)
  c.ge_foot();self.settle()
  self.assertEqual((c.ge_view(),c.ge_tuner(3),c.ge_tuner(6),c.ge_midi_bypass()),(0,0,0,1))
  c.ge_foot();self.settle();self.assert_off()
  c.ge_foot();self.settle();c.ge_ana_mock(1,1);self.settle();self.assertEqual(c.ge_bypass_status(),3)


class OnboardBypassUSBTests(OnboardBypassTests):
 usb=True
