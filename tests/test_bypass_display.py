"""Read real rendered RGB565 panel and LED through the controller entry points."""
import ctypes as ct, unittest, os
from pathlib import Path
from tools.host import build
import settings_nav as N
ROOT=Path(__file__).resolve().parents[1]
class BypassDisplayTests(unittest.TestCase):
 usb=False
 @classmethod
 def setUpClass(cls):
  usb=cls.usb
  cls.c=ct.CDLL(str(build(ROOT/('build/bypass_display_usb.so' if usb else 'build/bypass_display.so'),ROOT/'tests/slot_editor_host.c',includes=[ROOT/'tests/stubs'],flags=['-DFROST_TEST_USB_MONITOR=1'] if usb else [])))
  cls.c.ge_ana_label.restype=ct.c_char_p
 def setUp(self):
  self.c.ge_init();self.c.ge_pump(100);self.c.ge_paint()
 def cc(self,v):
  self.c.ge_midi(0x0b,0xb0,0,v)
 def select(self):
  c=self.c;c.ge_long_press();N.go_row(c,N.BYPASS);c.ge_press();c.ge_turn(1);c.ge_press();N.leave(c);c.ge_pump(100)
 def pixels(self):
  c=self.c;self.assertEqual(c.ge_paint(),0);self.assertTrue(c.ge_screen_is_frame())
  return [c.ge_pixel(i) for i in range(12800)]
 def check_card(self,digital):
  c=self.c;pix=self.pixels();ink=c.ge_bypass_color(digital)
  # both lines of the card visible at centre: count actual pixels in the
  # two text regions, avoiding the outline, not only a label getter.
  for a,b in ((16,38),(43,65)):
   self.assertGreater(sum(pix[y*160+x]==ink for y in range(a,b) for x in range(5,155)),200)
  self.assertEqual(c.ge_led(),0x01000200 if digital else 0x01020202)
  return pix
 def test_digital_engage_release_restores_home(self):
  c=self.c;normal=self.pixels();self.cc(127)
  self.assertEqual(c.ge_bypass_status(),1);self.assertEqual(c.ge_led(),0x01000000)
  c.ge_pump(15);self.assertEqual(c.ge_bypass_status(),2);self.assertNotEqual(self.check_card(1),normal)
  self.cc(0);c.ge_pump(15);self.assertEqual(c.ge_bypass_status(),0)
  self.assertEqual(self.pixels(),normal)
 def test_true_ack_and_stale_timeout_redraw(self):
  c=self.c;self.select();self.cc(127);c.ge_pump(15)
  self.assertEqual(c.ge_bypass_status(),1);self.assertEqual(c.ge_led(),0x01000000)
  self.pixels()
  c.ge_ana_mock(1,1);c.ge_pump(15);self.assertEqual(c.ge_bypass_status(),3)
  true=self.check_card(0)
  c.ge_advance(500);self.assertEqual(c.ge_bypass_status(),1)
  self.assertNotEqual(self.pixels(),true)
  c.ge_pump(15);self.assertEqual(c.ge_bypass_status(),3);self.assertEqual(self.check_card(0),true)
 def test_home_modes_and_tuner_menu_are_preserved(self):
  c=self.c;self.cc(127);c.ge_pump(15);card=self.check_card(1)
  for v in (0,12,13,15): # chain, preset, stomp, setlist
   c.ge_bypass_home(v);self.assertEqual(self.check_card(1),card)
  c.ge_bypass_home(0);c.ge_foot_hold();self.assertEqual(c.ge_view(),14)
  self.assertEqual(c.ge_bypass_status(),0);self.assertNotEqual(self.pixels(),card)
  c.ge_foot();c.ge_pump(15);self.assertEqual(c.ge_view(),0);self.assertEqual(self.check_card(1),card)
  c.ge_long_press();self.assertEqual(c.ge_view(),9);self.assertNotEqual(self.pixels(),card)
  N.leave(c);self.assertEqual(self.check_card(1),card)
 def test_incompatible_output_does_not_show_true(self):
  c=self.c;self.select();c.ge_bypass_output(1,0);self.cc(127);c.ge_pump(15)
  self.assertEqual(c.ge_bypass_status(),2);self.check_card(1)
 def test_lost_analog_response_never_displays_true(self):
  c=self.c;c.ge_ana_mock(2,0);self.select();self.cc(127);c.ge_pump(50)
  self.assertEqual(c.ge_bypass_status(),1);self.assertNotEqual(c.ge_led(),0x01020202)
  self.assertTrue(c.ge_dsp_global_flags()&2)

 def test_confirmed_digital_fallback_after_true_settle_window(self):
  c=self.c;self.select();self.cc(127)
  for _ in range(6):
   c.ge_pump(5);self.assertEqual(c.ge_bypass_status(),1)
   self.assertEqual(c.ge_led(),0x01000000);self.pixels()
  c.ge_pump(10);self.assertEqual(c.ge_bypass_status(),2);self.check_card(1)
  c.ge_ana_mock(1,1);c.ge_pump(15);self.assertEqual(c.ge_bypass_status(),3);self.check_card(0)
 def test_repeated_off_on_gets_fresh_settle_window(self):
  c=self.c;self.select();self.cc(127);c.ge_pump(50);self.assertEqual(c.ge_bypass_status(),2)
  self.cc(0);c.ge_pump(15);self.assertEqual(c.ge_bypass_status(),0)
  self.cc(127);c.ge_pump(15);self.assertEqual(c.ge_bypass_status(),1);self.assertEqual(c.ge_led(),0x01000000)
 def test_true_reentry_requires_a_new_applied_route_reply(self):
  c=self.c;self.select();c.ge_ana_mock(1,1);self.cc(127);c.ge_pump(15)
  self.assertEqual(c.ge_bypass_status(),3)
  self.cc(0)
  for _ in range(5):
   c.ge_pump(1)
   if not c.ge_dsp_global_flags()&2:break
  self.assertFalse(c.ge_dsp_global_flags()&2)
  self.cc(127)
  self.assertEqual(c.ge_bypass_status(),1)
  self.assertEqual(c.ge_led(),0x01000000)
  c.ge_pump(15);self.assertEqual(c.ge_bypass_status(),3);self.check_card(0)

 def test_inflight_old_ack_cannot_confirm_new_engagement(self):
  c=self.c;self.select();c.ge_ana_mock(1,1);self.cc(127);c.ge_pump(15)
  self.assertEqual(c.ge_bypass_status(),3)
  c.ge_advance(150)
  self.assertEqual(c.ge_prepare(),28)
  self.assertEqual(c.ge_prepared_word(0)&255,0x54)
  self.cc(0);self.cc(127)
  self.assertEqual(c.ge_bypass_status(),1)
  c.ge_deliver() # reply to the poll prepared before this off/on interval
  self.assertEqual(c.ge_bypass_status(),1)
  self.assertEqual(c.ge_led(),0x01000000)
  c.ge_pump(15);self.assertEqual(c.ge_bypass_status(),3)

 def test_old_dsp_explicit_ack_reports_digital_fallback(self):
  c=self.c;c.ge_init();c.ge_ana_mock(0,0);c.ge_pump(100)
  self.select();self.cc(127);c.ge_pump(50)
  self.assertEqual(c.ge_ana_failed(),1);self.assertEqual(c.ge_bypass_status(),2);self.check_card(1)
  self.assertEqual(c.ge_ana_indicator(),0)
 def test_timeout_does_not_claim_a_confirmed_route(self):
  c=self.c;c.ge_ana_mock(2,0);self.select();self.cc(127);c.ge_pump(200)
  self.assertEqual(c.ge_ana_failed(),1);self.assertEqual(c.ge_bypass_status(),4)
  self.assertEqual(c.ge_led(),0x01000000)
  unknown=self.pixels()
  c.ge_ana_mock(1,1);c.ge_pump(70)
  self.assertEqual(c.ge_ana_failed(),0);self.assertEqual(c.ge_bypass_status(),3)
  self.assertNotEqual(self.check_card(0),unknown)
  self.cc(0);c.ge_pump(15)
  self.assertEqual(c.ge_bypass_status(),0)

 def test_recover_lost_confirmation_after_true_was_applied(self):
  c=self.c;self.select();self.cc(127);c.ge_ana_mock(1,1);c.ge_pump(30)
  self.assertEqual(c.ge_bypass_status(),3)
  c.ge_ana_mock(2,0);c.ge_pump(150)
  self.assertEqual(c.ge_bypass_status(),4)
  self.assertEqual(c.ge_led(),0x01000000)
  c.ge_ana_mock(1,1);c.ge_pump(70)
  self.assertEqual(c.ge_bypass_status(),3)
  self.check_card(0)


class BypassDisplayUSBTests(BypassDisplayTests):
 usb=True
