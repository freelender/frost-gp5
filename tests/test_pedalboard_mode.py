"""ANA5 carousel and automatic bypass through actual controller entry points."""
import ctypes as ct, unittest, os
from pathlib import Path
from tools.host import build
import settings_nav as N
ROOT=Path(__file__).resolve().parents[1]
BOARD=19
class PedalboardTests(unittest.TestCase):
 usb=False
 @classmethod
 def setUpClass(cls):
  usb=cls.usb
  cls.c=ct.CDLL(str(build(ROOT/('build/pedalboard_usb.so' if usb else 'build/pedalboard.so'),ROOT/'tests/slot_editor_host.c',includes=[ROOT/'tests/stubs'],flags=['-DFROST_EDITOR_WRITE_MS=120u']+(['-DFROST_TEST_USB_MONITOR=1'] if usb else []))))
  cls.c.ge_home_label.restype=ct.c_char_p
 def setUp(self):
  self.c.ge_init();self.settle()
 def settle(self):
  self.c.ge_pump(80);self.c.ge_paint();self.c.ge_pump(25);self.c.ge_paint()
 def types(self):
  return [i for i in range(9) if self.c.ge_type(i)!=255]
 def states(self):return [self.c.ge_actual_enabled(i) for i in range(9)]
 def all_off(self):
  for i in self.types():self.c.ge_enable(i,0)
  self.settle()
 def mode(self,analog=True):
  c=self.c;c.ge_long_press()
  if analog:N.set_value(c,N.BYPASS,1)
  N.set_value(c,N.HOME,2)
  self.assertEqual(c.ge_home_label(),b'PEDALBOARD')
  N.leave(c);self.settle()
  self.assertEqual(c.ge_view(),BOARD);self.assertEqual(c.ge_board_mode(),1)
 def select(self,s):
  c=self.c
  for i in range(12):
   if c.ge_view()==BOARD and not c.ge_board_group() and c.ge_selected()==s:return
   c.ge_turn(1)
  self.fail('slot not found')
 def route(self,on):
  c=self.c
  self.assertEqual(c.ge_board_auto(),on);self.assertEqual(bool(c.ge_dsp_global_flags()&2),bool(on or c.ge_midi_bypass()))
 def test_stacked_effects_and_auto_bypass_only_after_last_off(self):
  c=self.c;self.all_off();self.mode();self.route(1)
  c.ge_ana_mock(1,1);self.settle();self.assertEqual(c.ge_bypass_status(),3)
  a,b=self.types()[:2];self.select(a);c.ge_foot()
  self.assertEqual(c.ge_board_auto(),1) # queued, not acknowledged
  self.settle();self.route(0);self.assertEqual(sum(self.states()),1)
  c.ge_ana_mock(1,0);self.settle();self.select(b);before=self.states()
  self.assertEqual(sum(before),1);c.ge_foot();self.settle();self.route(0);self.assertEqual(sum(self.states()),2)
  self.select(a);c.ge_foot();self.settle();self.route(0);self.assertEqual(sum(self.states()),1)
  self.select(b);c.ge_foot();self.assertEqual(c.ge_board_auto(),0)
  self.settle();self.route(1);self.assertEqual(sum(self.states()),0)
  c.ge_ana_mock(1,1);self.settle();self.assertEqual(c.ge_bypass_status(),3)
 def test_auto_release_during_streaming_knob_edits(self):
  c=self.c;self.all_off();self.mode();c.ge_ana_mock(1,1);self.settle();self.route(1)
  a=self.types()[0];self.select(a);c.ge_foot()
  self.assertEqual(c.ge_board_auto(),1) # no enable acknowledgement yet
  active=0;dirty=0
  for i in range(150):
   c.ge_midi(11,176,10,20+(i%60));c.ge_pump(1)
   if c.ge_actual_enabled(a):active+=1
   if c.ge_dirty(c.ge_order(0))&1:dirty+=1
   if active>=12:
    self.route(0)
  self.assertGreater(active,100)
  self.assertGreater(dirty,100) # real pending parameter writes throughout
 def test_auto_release_waits_for_lost_enable_ack(self):
  c=self.c;self.all_off();self.mode();c.ge_ana_mock(1,1);self.settle();self.route(1)
  a=self.types()[0];self.select(a);c.ge_drop(1,1);c.ge_foot()
  for _ in range(20):
   c.ge_pump(1)
   if c.ge_actual_enabled(a):break
  self.assertEqual(c.ge_actual_enabled(a),1) # DSP applied, reply was lost
  self.assertNotEqual(c.ge_dirty(a),0)
  self.route(1)
  self.settle();self.route(0)
 def test_auto_reentry_waits_for_new_route_ack(self):
  c=self.c;self.all_off();self.mode();c.ge_ana_mock(1,1);self.settle()
  self.assertEqual(c.ge_bypass_status(),3)
  a=self.types()[0];self.select(a);c.ge_foot()
  for _ in range(20):
   c.ge_pump(1)
   if not c.ge_board_auto() and not c.ge_dsp_global_flags()&2:break
  self.route(0)
  c.ge_foot()
  for _ in range(20):
   c.ge_pump(1)
   if c.ge_board_auto():break
  self.assertEqual(c.ge_board_auto(),1)
  self.assertEqual(c.ge_bypass_status(),1)
  self.assertEqual(c.ge_led(),0x01000000)
  self.settle();self.route(1);self.assertEqual(c.ge_bypass_status(),3)
 def test_browsing_does_not_change_signal_or_preset(self):
  c=self.c;self.mode();before=self.states();bypass=c.ge_board_auto();preset=c.ge_current_preset()
  for _ in range(15):c.ge_turn(1);self.settle();self.assertEqual(before,self.states());self.route(bypass);self.assertEqual(c.ge_current_preset(),preset)
  self.select(self.types()[0]);c.ge_press();self.assertEqual(c.ge_view(),1)
  c.ge_foot();self.assertEqual(c.ge_view(),BOARD);self.assertEqual(before,self.states())
 def test_active_effect_keeps_dsp_and_midi_override_is_absolute(self):
  c=self.c;self.all_off();a=self.types()[0];c.ge_enable(a,1);self.settle();self.mode();self.route(0)
  c.ge_midi(11,176,0,127);self.settle();self.assertEqual(c.ge_board_auto(),0);self.assertTrue(c.ge_dsp_global_flags()&2)
  c.ge_midi(11,176,0,0);self.settle();self.route(0)
  self.assertEqual(c.ge_actual_enabled(a),1)
 def test_tuner_releases_auto_and_rearms_after_exit(self):
  c=self.c;self.all_off();self.mode();self.route(1)
  c.ge_ana_mock(1,1);self.settle();self.assertEqual(c.ge_bypass_status(),3)
  c.ge_foot_hold();c.ge_ana_mock(1,0);self.settle()
  self.assertEqual((c.ge_view(),c.ge_tuner(3),c.ge_tuner(6)),(14,1,1));self.route(0)
  c.ge_foot();self.settle();self.assertEqual((c.ge_view(),c.ge_tuner(3)),(BOARD,0));self.route(1)
  c.ge_ana_mock(1,1);self.settle();self.assertEqual(c.ge_bypass_status(),3)
  self.assertEqual(sum(self.states()),0)
 def test_home_mode_persists_and_old_home_field_is_compatible(self):
  c=self.c;self.all_off();self.mode();self.assertEqual(c.ge_bypass_glb_byte(51)&4,4);self.assertEqual(c.ge_bypass_glb_byte(9),0)
  c.ge_reboot();self.settle();self.assertEqual(c.ge_view(),BOARD);self.assertEqual(c.ge_board_mode(),1);self.assertEqual(c.ge_home_label(),b'PEDALBOARD')
  # no volatile manual bypass restored; boot preset may contain effects
  self.assertEqual(c.ge_midi_bypass(),0);self.assertEqual(c.ge_board_auto(),not any(self.states()))
 def test_digital_preference_and_midi_effects_reconcile(self):
  c=self.c;self.all_off();self.mode(analog=False);self.route(1);self.assertEqual(c.ge_bypass_status(),2)
  a=self.types()[0];pos=[c.ge_order(i) for i in range(9)].index(a)
  c.ge_midi(11,176,pos+1,127);self.settle();self.route(0);self.assertEqual(c.ge_actual_enabled(a),1)
  c.ge_midi(11,176,pos+1,0);self.settle();self.route(1);self.assertEqual(c.ge_bypass_status(),2)
 def test_leave_board_restores_normal_mode_without_forcing_manual_bypass(self):
  c=self.c;self.all_off();self.mode();self.route(1)
  c.ge_long_press();N.set_value(c,N.HOME,1);N.leave(c);self.settle()
  self.assertEqual(c.ge_view(),0);self.assertEqual(c.ge_board_mode(),0);self.route(0)
 def test_home_change_interrupted_by_midi_tuner_stays_in_sync(self):
  c=self.c;self.all_off()
  def interrupted_home(turns,view,mode):
   c.ge_long_press();N.set_value(c,N.HOME,turns);self.settle()
   c.ge_midi(11,176,105,127);self.settle()
   self.assertEqual(c.ge_view(),14)
   c.ge_midi(11,176,105,0);self.settle()
   self.assertEqual(c.ge_view(),view)
   self.assertEqual(c.ge_board_mode(),mode)
   self.route(mode)
  interrupted_home(2,BOARD,1) # CHAIN -> BOARD
  interrupted_home(1,0,0) # BOARD -> CHAIN
  a=self.types()[0];c.ge_enable(a,1);self.settle();c.ge_select(a);c.ge_foot();self.settle()
  self.assertEqual(sum(self.states()),0);self.route(0)
  interrupted_home(2,BOARD,1)
  interrupted_home(-1,13,0) # BOARD -> STOMP
  c.ge_enable(a,1);self.settle();c.ge_select(a);c.ge_foot();self.settle()
  self.assertEqual(sum(self.states()),0);self.route(0)
 def test_background_save_failure_visible_on_board_and_retry_clears_it(self):
  c=self.c
  c.ge_message.restype=ct.c_char_p
  self.mode(analog=False)
  def frame():
   self.assertEqual(c.ge_paint(),0)
   self.assertTrue(c.ge_screen_is_frame())
   return [c.ge_pixel(i) for i in range(12800)]
  def save_menu():
   self.preset_card()
   c.ge_press()
   self.assertEqual(c.ge_view(),3)
   c.ge_turn(4-c.ge_preset_choice())
   c.ge_press()
   self.assertEqual(c.ge_view(),4)
   c.ge_turn(2)
   c.ge_press()
   self.assertEqual(c.ge_view(),BOARD)
  # No physical writes: inject a failure in the fixture after the SAVE is accepted.
  c.ge_flash_cut(1,0)
  save_menu()
  self.settle()
  self.assertEqual(c.ge_capture_error(),1)
  self.assertEqual(c.ge_message(),b'SAVE FAILED')
  self.assertEqual(c.ge_popup(),0)
  self.assertFalse(c.ge_store_preset(4))
  failed=frame()
  self.preset_card()
  c.ge_foot()
  self.settle()
  self.assertEqual(c.ge_bypass_status(),2)
  self.assertEqual(c.ge_message(),b'SAVE FAILED')
  bypass_failed=frame()
  self.assertEqual(bypass_failed[69*160:],failed[69*160:])
  c.ge_foot()
  self.settle()
  c.ge_flash_cut(0,0)
  save_menu()
  self.settle()
  self.assertEqual(c.ge_capture_error(),0)
  self.assertEqual(c.ge_message(),b'')
  self.assertTrue(c.ge_store_preset(4))
  healthy=frame()
  # The carousel is untouched; only its footer changes to the visible alert.
  self.assertEqual(failed[:69*160],healthy[:69*160])
  self.assertGreater(sum(a!=b for a,b in zip(failed[69*160:],healthy[69*160:])),100)
  self.assertGreater(failed[69*160:].count(0xf6aa),70)
  self.assertNotIn(0xf6aa,healthy[69*160:])

 def test_display_real_frame_shows_carousel(self):
  c=self.c;self.mode();self.assertEqual(c.ge_paint(),0);self.assertTrue(c.ge_screen_is_frame())
  a=[c.ge_pixel(i) for i in range(12800)]
  c.ge_turn(1);self.settle();b=[c.ge_pixel(i) for i in range(12800)]
  self.assertNotEqual(a,b);self.assertEqual(c.ge_board_mode(),1)

 def select_group(self):
  c=self.c
  for _ in range(13):
   if c.ge_view()==BOARD and c.ge_board_group():return
   c.ge_turn(1)
  self.fail("CTL group not found")
 def assign_group(self):
  c=self.c;self.select_group();before=self.states();c.ge_press()
  self.assertEqual(c.ge_view(),20);self.assertEqual(c.ge_board_ctl_pos(),0)
  order=[c.ge_order(i) for i in range(9)]
  targets=[i for i in order if i in self.types()][:2]
  c.ge_press();c.ge_turn(1);c.ge_press()
  self.assertEqual(c.ge_ctl_mask(),sum(1<<i for i in targets))
  self.assertEqual(before,self.states())
  c.ge_foot();self.settle();self.assertEqual(c.ge_view(),BOARD);self.assertTrue(c.ge_board_group())
  return targets
 def test_ctl_group_atomic_engage_disengage_and_auto(self):
  c=self.c;self.all_off();self.mode();self.route(1)
  targets=self.assign_group();before=c.ge_actual_revision()
  c.ge_foot();self.settle();self.route(0)
  self.assertEqual(c.ge_actual_revision(),before+1)
  self.assertEqual({i for i in range(9) if self.states()[i]},set(targets))
  c.ge_foot();self.settle();self.route(1);self.assertEqual(sum(self.states()),0)
 def test_ctl_group_mixed_state_and_individual_unassigned_effect(self):
  c=self.c;self.all_off();self.mode();a,b=self.assign_group()
  solo=next(i for i in self.types() if i not in (a,b))
  self.select(solo);c.ge_foot();self.settle();self.route(0)
  self.select(a);c.ge_foot();self.settle()
  self.select_group();c.ge_foot();self.settle();self.assertEqual(sum(self.states()),3)
  self.assertEqual(self.states()[a],1);self.assertEqual(self.states()[b],1)
  c.ge_foot();self.settle();self.route(0)
  self.assertEqual(sum(self.states()),1);self.assertEqual(self.states()[solo],1)
  self.select(solo);c.ge_foot();self.settle();self.route(1)
 def test_ctl_group_hold_tuner_cancels_group_tap(self):
  c=self.c;self.all_off();self.mode();self.assign_group()
  before=self.states();c.ge_foot_hold();self.settle()
  self.assertEqual(c.ge_view(),14);self.assertEqual(self.states(),before)
  c.ge_foot();self.settle();self.assertEqual(c.ge_view(),BOARD);self.assertTrue(c.ge_board_group())
  self.assertEqual(self.states(),before);self.route(1)
 def test_ctl_assignment_preserved_by_existing_preset_save_and_recall(self):
  c=self.c;self.all_off();self.mode();targets=self.assign_group();mask=sum(1<<i for i in targets)
  self.assertEqual(c.ge_flash_save(0),1);self.settle();self.assertEqual(c.ge_ctl_mask(),mask)
  c.ge_set_ctl_mask(0);self.assertEqual(c.ge_flash_load(0),1);self.settle()
  self.assertEqual(c.ge_ctl_mask(),mask)
  c.ge_reboot();self.settle();self.assertEqual(c.ge_board_mode(),1)
  self.assertEqual(c.ge_ctl_mask(),mask)

 def test_auto_bypass_switching_does_not_flash_green_on_last_effect_off(self):
  c=self.c;self.all_off();self.mode();a=self.types()[0];self.select(a)
  c.ge_foot();self.settle();self.route(0)
  c.ge_ana_mock(1,0);self.settle();c.ge_foot()
  for _ in range(10):
   c.ge_pump(2)
   if c.ge_board_auto():break
  self.assertEqual(c.ge_board_auto(),1)
  c.ge_pump(5);self.assertEqual(c.ge_bypass_status(),1);self.assertEqual(c.ge_led(),0x01000000)
  c.ge_ana_mock(1,1);c.ge_pump(15);self.assertEqual(c.ge_bypass_status(),3);self.assertEqual(c.ge_led(),0x01020202)
 def preset_card(self):
  c=self.c
  for _ in range(16):
   if c.ge_view()==12:return
   c.ge_turn(1)
  self.fail("preset card not found")
 def test_preset_card_tap_toggles_whole_pedal_not_preset(self):
  c=self.c
  self.assertEqual(c.ge_flash_save(0),1);self.settle()
  self.assertEqual(c.ge_flash_save(1),1);self.settle()
  self.assertEqual(c.ge_flash_load(0),1);self.settle()
  self.mode(analog=False)
  self.preset_card();before=self.states();preset=c.ge_current_preset()
  c.ge_foot();self.settle();self.assertEqual(c.ge_midi_bypass(),1)
  self.assertEqual(c.ge_dsp_global_flags()&2,2);self.assertEqual(c.ge_bypass_status(),2)
  self.assertEqual((c.ge_view(),c.ge_current_preset()),(12,preset));self.assertEqual(before,self.states())
  c.ge_foot();self.settle();self.assertEqual(c.ge_midi_bypass(),0);self.route(not any(before))
  self.assertEqual((c.ge_view(),c.ge_current_preset()),(12,preset));self.assertEqual(before,self.states())
  c.ge_foot_hold();self.settle();self.assertEqual(c.ge_view(),14);self.assertEqual(c.ge_midi_bypass(),0)
  c.ge_foot();self.settle();self.assertEqual(c.ge_view(),12)
  c.ge_press();self.assertEqual(c.ge_view(),3) # ordinary preset list remains reachable via PARA
 def test_preset_card_true_bypass_no_green_and_auto_remains_when_empty(self):
  c=self.c;self.mode();self.preset_card();before=self.states();preset=c.ge_current_preset()
  c.ge_foot();c.ge_pump(15)
  self.assertEqual(c.ge_midi_bypass(),1);self.assertEqual(c.ge_bypass_status(),1)
  self.assertEqual(c.ge_led(),0x01000000)
  c.ge_ana_mock(1,1);c.ge_pump(15)
  self.assertEqual(c.ge_bypass_status(),3);self.assertEqual(c.ge_led(),0x01020202)
  self.assertEqual(c.ge_current_preset(),preset);self.assertEqual(self.states(),before)
  c.ge_foot();self.settle();self.assertEqual(c.ge_midi_bypass(),0)
  self.all_off();self.route(1);self.preset_card()
  c.ge_foot();self.settle();self.assertEqual(c.ge_midi_bypass(),1)
  c.ge_foot();self.settle();self.assertEqual(c.ge_midi_bypass(),0)
  self.route(1) # no effects remain, so auto bypass still holds
 def test_preset_card_full_screen_confirmed_bypass_and_restoration(self):
  c=self.c;self.mode(analog=False);self.preset_card()
  def frame():
   self.assertEqual(c.ge_paint(),0);self.assertTrue(c.ge_screen_is_frame())
   return [c.ge_pixel(i) for i in range(12800)]
  original=frame();preset=c.ge_current_preset();states=self.states()
  c.ge_foot();self.settle();self.assertEqual(c.ge_bypass_status(),2)
  digital=frame();color=c.ge_bypass_color(1)
  # A footer alone cannot pass: large text must occupy both central bands.
  for a,b in ((18,40),(45,67)):
   self.assertGreater(sum(digital[y*160+x]==color for y in range(a,b) for x in range(6,154)),250)
  self.assertGreater(sum(digital[y*160+x]==color for y in range(2,10) for x in range(6,154)),20)
  self.assertNotEqual(digital,original);self.assertEqual(c.ge_led(),0x01000200)
  c.ge_foot();self.settle();self.assertEqual(frame(),original)
  self.assertEqual(c.ge_current_preset(),preset);self.assertEqual(self.states(),states)
 def test_preset_card_true_bypass_full_screen_not_stale_or_green(self):
  c=self.c;self.mode();self.preset_card()
  def frame():
   self.assertEqual(c.ge_paint(),0);self.assertTrue(c.ge_screen_is_frame())
   return [c.ge_pixel(i) for i in range(12800)]
  before=frame();c.ge_foot();c.ge_pump(15)
  self.assertEqual(c.ge_bypass_status(),1);self.assertEqual(c.ge_led(),0x01000000)
  checking=frame();self.assertNotEqual(checking,before)
  c.ge_ana_mock(1,1);c.ge_pump(15);self.assertEqual(c.ge_bypass_status(),3)
  true=frame();white=c.ge_bypass_color(0);green=c.ge_bypass_color(1)
  for a,b in ((18,40),(45,67)):
   self.assertGreater(sum(true[y*160+x]==white for y in range(a,b) for x in range(6,154)),250)
  self.assertNotEqual(true,checking);self.assertNotIn(green,true);self.assertEqual(c.ge_led(),0x01020202)
  c.ge_foot();self.settle();c.ge_ana_mock(1,0);self.settle();self.assertEqual(frame(),before)
 def test_midi_ctl_and_pedalboard_card_share_group_semantics(self):
  c=self.c;self.all_off();self.mode();a,b=self.assign_group()
  solo=next(i for i in self.types() if i not in (a,b))
  self.select(solo);c.ge_foot();self.settle()
  self.select(a);c.ge_foot();self.settle()
  # Real channel-16 Chocolate footswitch definition: tap kind 5 (CTL).
  def midi_ctl():
   for i,v in enumerate((5,0,0,0)+(0,)*8):c.ge_midi(11,0xbf,16+i,v)
   c.ge_midi(11,0xbf,28,0);c.ge_midi(11,0xbf,29,0);self.settle()
  midi_ctl();self.assertEqual(self.states()[a],1);self.assertEqual(self.states()[b],1);self.assertEqual(self.states()[solo],1)
  self.select_group();c.ge_foot();self.settle()
  self.assertEqual(self.states()[a],0);self.assertEqual(self.states()[b],0);self.assertEqual(self.states()[solo],1)
  midi_ctl();self.assertEqual(self.states()[a],1);self.assertEqual(self.states()[b],1)
  midi_ctl();self.assertEqual(self.states()[a],0);self.assertEqual(self.states()[b],0);self.assertEqual(self.states()[solo],1)


 def test_queued_midi_ctl_matches_idle_group_toggle(self):
  c=self.c;self.all_off();self.mode(analog=False);a,b=self.assign_group()
  solo=next(i for i in self.types() if i not in (a,b))
  c.ge_enable(solo,1);self.settle()
  def tap():
   for i,v in enumerate((5,0,0,0)+(0,)*8):c.ge_midi(11,0xbf,16+i,v)
   c.ge_midi(11,0xbf,28,0);c.ge_midi(11,0xbf,29,0)
  for start in ((1,0),(0,1),(0,0),(1,1)):
   for presses in (2,3,4,1):
    with self.subTest(start=start,presses=presses):
     c.ge_enable(a,start[0]);c.ge_enable(b,start[1]);self.settle()
     c.ge_host_wrote_flash();self.assertEqual(c.ge_midi_editable(),0)
     for _ in range(presses):tap()
     self.assertEqual((self.states()[a],self.states()[b]),start)
     c.ge_advance(2001);self.settle()
     enabled=all(start)
     for _ in range(presses):enabled=not enabled
     self.assertEqual((self.states()[a],self.states()[b]),(enabled,enabled))
     self.assertEqual(self.states()[solo],1)


class PedalboardUSBTests(PedalboardTests):
 usb=True
