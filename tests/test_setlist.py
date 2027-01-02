"""Website song storage and real controller navigation on simulated flash."""
import ctypes as ct
import os
import copy
import json
import shutil
import subprocess
import unittest
from pathlib import Path
import test_web_store as W
import settings_nav

ROOT=Path(__file__).resolve().parents[1]

@unittest.skipUnless(shutil.which('node'),'Node.js needed')
class SetlistTests(unittest.TestCase):
    usb = False

    @classmethod
    def setUpClass(cls):
        name = 'setlist_editor_usb' if cls.usb else 'setlist_editor'
        suffix = '.dll' if os.name == 'nt' else '.so'
        flags = ['-DFROST_TEST_USB_MONITOR=1'] if cls.usb else []
        c=cls.lib=ct.CDLL(str(W.build(ROOT/'build'/(name+suffix),ROOT/'tests/slot_editor_host.c',includes=[ROOT/'tests/stubs'],flags=flags)))
        c.ge_host.argtypes=[ct.POINTER(ct.c_uint8),ct.c_uint,ct.POINTER(ct.c_uint8)]
        c.ge_preset_label.restype=ct.c_char_p
        c.ge_footswitch_label.restype=ct.c_char_p
        for name in ('ge_song_name','ge_part_name'):
            getattr(cls.lib,name).restype=ct.c_char_p
    js=W.WebStoreTests.js
    host=W.WebStoreTests.host
    files=W.WebStoreTests.files
    idle=W.WebStoreTests.idle
    def settle(self,n=500):
        c=self.lib
        for _ in range(n):
            c.ge_pump(1);c.ge_tick_draw()
            if c.ge_ready() and not self.host([0x7e,0x1b])[7]:return
        self.fail('controller did not settle')
    def setUp(self):
        c=self.lib;c.ge_init();self.settle()
        for i in (0,1,2):self.assertEqual(c.ge_flash_save(i),1);self.settle()
        self.data={'format':'frost-setlist','version':1,'name':'Friday gig','songs':[
            {'id':3,'name':'First song','parts':[{'name':'Intro','preset':0},{'name':'Solo','preset':1}]},
            {'id':7,'name':'Second song','parts':[{'name':'Verse','preset':2}]}], 'order':[3,7,3]}
    def install(self):
        self.js(['setPut',self.data]);self.settle();self.lib.ge_set_global(0,3);self.lib.ge_reboot();self.settle()
        self.assertEqual(self.lib.ge_view(),15)
    def test_website_roundtrip_settings_preserve_and_reboot(self):
        c=self.lib;self.install()
        self.assertEqual(self.js(['setGet'])[0],self.data)
        self.assertEqual(c.ge_set_count(),3);self.assertEqual(c.ge_current_preset(),0)
        self.assertEqual(c.ge_song_name(),b'FIRST SONG');self.assertEqual(c.ge_part_name(),b'INTRO');self.assertEqual(c.ge_paint(),0)
        c.ge_set_global(1,0);c.ge_reboot();self.settle();self.assertEqual(c.ge_set_hold(),0)
        self.assertEqual(self.js(['setGet'])[0],self.data)
        self.assertEqual(self.files(),['glb-0',W.PST+'0'])   # the preset file of the slot layout
    def at(self):c=self.lib;return c.ge_set_order(),c.ge_set_part(),c.ge_current_preset()
    def arrive(self):
        c=self.lib
        for _ in range(500):
            if not c.ge_set_wanted():break
            c.ge_pump(1);c.ge_tick_draw()
        self.assertEqual(c.ge_set_wanted(),0);self.settle()
    def cc(self,n,v):self.lib.ge_midi(0xb,0xb0,n,v);self.arrive()
    def test_loop_setlist_crosses_songs_and_goes_round(self):
        c=self.lib;self.install();self.assertEqual(c.ge_set_hold(),0);c.ge_set_global(1,1);c.ge_set_global(2,1)   # HOLD BACK, LOOP SETLIST
        for want in ((0,1,1),(1,0,2),(2,0,0),(2,1,1),(0,0,0)):
            c.ge_foot();self.settle();self.assertEqual(self.at(),want)
        for want in ((2,1,1),(2,0,0),(1,0,2),(0,1,1),(0,0,0)):
            c.ge_foot_hold();self.settle();self.assertEqual(self.at(),want)
    def test_loop_song_is_the_default_and_stays_in_the_song(self):
        c=self.lib;self.install();self.assertEqual(c.ge_set_loop(),0);c.ge_set_global(1,1)
        for want in ((0,1,1),(0,0,0),(0,1,1)):
            c.ge_foot();self.settle();self.assertEqual(self.at(),want)
        for want in ((0,0,0),(0,1,1)):
            c.ge_foot_hold();self.settle();self.assertEqual(self.at(),want)
        c.ge_turn(1);c.ge_foot();self.settle();self.assertEqual(self.at(),(1,0,2))
        revision=c.ge_actual_revision();c.ge_foot();self.settle()                       # one part: no reload, no gap
        self.assertEqual((self.at(),c.ge_actual_revision()),((1,0,2),revision))
    def test_loop_and_song_hold_settings_persist(self):
        c=self.lib;self.install();c.ge_long_press()
        settings_nav.set_value(c,settings_nav.LOOP,1);settings_nav.set_value(c,settings_nav.HOLD,2);self.assertEqual(c.ge_paint(),0)
        settings_nav.leave(c);self.settle();c.ge_reboot();self.settle()
        self.assertEqual((c.ge_set_loop(),c.ge_set_hold(),c.ge_view()),(1,2,15));self.assertEqual(self.js(['setGet'])[0],self.data)
    def test_picked_song_waits_for_a_tap(self):
        c=self.lib;self.install();revision=c.ge_actual_revision()
        for turn,pick in ((1,1),(1,2),(1,-1),(-1,2),(-1,1)):                              # round both ways; the playing song is no pick
            c.ge_turn(turn);self.settle();self.assertEqual((c.ge_view(),c.ge_set_pick()),(15,pick));self.assertEqual(c.ge_paint(),0)
        self.assertEqual((self.at(),c.ge_actual_revision()),((0,0,0),revision))            # nothing loaded while turning
        c.ge_foot();self.settle();self.assertEqual((self.at(),c.ge_set_pick()),((1,0,2),-1))
        c.ge_turn(1);c.ge_press();self.settle();self.assertEqual((self.at(),c.ge_view()),((2,0,0),15))
    def test_picked_song_survives_the_tuner_and_back_drops_it(self):
        c=self.lib;self.install();c.ge_turn(1);c.ge_foot_hold();self.settle();self.assertEqual(c.ge_view(),14)
        c.ge_foot();self.settle();self.assertEqual((c.ge_view(),c.ge_set_pick()),(15,1))
        c.ge_set_global(1,1);c.ge_foot_hold();self.settle();self.assertEqual((c.ge_set_pick(),self.at()),(-1,(0,0,0)))
        c.ge_turn(1);c.ge_long_press();self.settle();self.assertEqual(c.ge_set_pick(),-1)
    def test_picked_song_with_a_missing_preset_keeps_the_sound(self):
        c=self.lib;self.data['songs'][1]['parts'][0]['preset']=59;self.install();revision=c.ge_actual_revision()
        c.ge_turn(1);c.ge_foot();self.settle();self.assertEqual((c.ge_set_pick(),c.ge_set_pick_error()),(1,1));self.assertEqual(c.ge_paint(),0)
        self.assertEqual((self.at(),c.ge_actual_revision()),((0,0,0),revision))
        c.ge_turn(1);self.assertEqual(c.ge_set_pick_error(),0);c.ge_foot();self.settle();self.assertEqual(self.at(),(2,0,0))
    def test_hold_song_goes_to_the_next_song(self):
        c=self.lib;self.install();c.ge_set_global(1,2)
        for want in ((1,0,2),(2,0,0),(0,0,0)):
            c.ge_foot_hold();self.settle();self.assertEqual((self.at(),c.ge_view()),(want,15))
        c.ge_turn(-1);c.ge_foot_hold();self.settle();self.assertEqual(self.at(),(2,0,0))   # a picked song: that one
        c.ge_press();c.ge_foot_hold();self.settle();self.assertEqual((self.at(),c.ge_view()),((0,0,0),0))   # on the chain too
        c.ge_set_global(3,0);c.ge_foot_hold();self.settle();self.assertEqual(c.ge_view(),14)   # LIST = PRESETS: the tuner
    def test_midi_moves_through_the_setlist(self):
        c=self.lib;self.install()
        for n,v,want in ((115,127,(0,1,1)),(115,0,(0,1,1)),(115,127,(0,0,0)),(114,127,(0,1,1)),(117,127,(1,0,2)),(116,127,(0,0,0)),(116,127,(2,0,0)),
                         (118,2,(1,0,2)),(118,0,(1,0,2)),(118,4,(1,0,2)),(118,1,(0,0,0))):
            self.cc(n,v);self.assertEqual(self.at(),want,(n,v))
        c.ge_set_global(2,1)
        while not c.ge_set_count():c.ge_pump(1);c.ge_tick_draw()                          # the song list is back after a storage write
        self.cc(114,127);self.assertEqual(self.at(),(2,1,1))
        for _ in range(2):c.ge_midi(0xb,0xb0,117,127)                                     # two at once: both count
        self.arrive();self.assertEqual(self.at(),(1,0,2))
    def test_midi_songs_with_list_on_presets(self):
        """Song commands show the song card, preset commands the chain; the place in the setlist is kept."""
        c=self.lib;self.install();c.ge_set_global(3,0);c.ge_reboot();self.settle();self.assertEqual(c.ge_view(),0)
        self.cc(117,127);self.assertEqual((self.at(),c.ge_view()),((0,0,0),15))           # the first one starts the setlist
        self.cc(117,127);self.assertEqual((self.at(),c.ge_view()),((1,0,2),15))
        c.ge_midi(0xc,0xc0,1,0);self.settle();self.assertEqual((self.at(),c.ge_view()),((1,0,1),0))
        self.cc(117,127);self.assertEqual((self.at(),c.ge_view()),((2,0,0),15))
        c.ge_press();self.assertEqual(c.ge_view(),0);c.ge_turn(-1);self.assertEqual(c.ge_view(),12)
    def test_midi_song_returns_to_live_pedalboard_home(self):
        c=self.lib;self.install();c.ge_set_global(3,0);c.ge_reboot();self.settle()
        self.assertEqual(c.ge_view(),0)
        c.ge_long_press();settings_nav.set_value(c,settings_nav.HOME,2)
        settings_nav.leave(c);self.settle()
        self.assertEqual((c.ge_view(),c.ge_board_mode()),(19,1))
        self.cc(117,127);self.assertEqual(c.ge_view(),15)
        c.ge_press();self.assertEqual((c.ge_view(),c.ge_board_mode()),(19,1))
        self.assertEqual(c.ge_paint(),0)
        self.cc(117,127);self.assertEqual(c.ge_view(),15)
        c.ge_turn(1);self.assertNotEqual(c.ge_set_pick(),-1)
        c.ge_press();self.settle();self.assertEqual(c.ge_view(),15)
        c.ge_press();self.assertEqual((c.ge_view(),c.ge_board_mode()),(19,1))
    def test_direct_midi_preset_from_board_song_and_tuner_keeps_tap(self):
        c = self.lib
        self.install()
        c.ge_set_global(3, 0)
        c.ge_reboot()
        self.settle()
        c.ge_long_press()
        settings_nav.set_value(c, settings_nav.FOOTSWITCH, 3)
        self.assertEqual(c.ge_footswitch_label(), b'BYPASS')
        settings_nav.set_value(c, settings_nav.HOME, 2)
        settings_nav.leave(c)
        self.settle()
        for tuner in (False, True):
            self.cc(117, 127)
            self.assertEqual(c.ge_view(), 15)
            if tuner:
                c.ge_midi(0xb, 0xb0, 105, 127)
                self.settle()
                self.assertEqual(c.ge_view(), 14)
            target = (c.ge_current_preset()+1)%3
            c.ge_midi(0xc, 0xc0, target, 0)
            self.settle()
            self.assertEqual(c.ge_current_preset(), target)
            if tuner:
                self.assertEqual(c.ge_view(), 14)
                c.ge_midi(0xb, 0xb0, 105, 0)
                self.settle()
            self.assertEqual((c.ge_view(), c.ge_board_mode()), (19, 1))
            selected = c.ge_selected()
            for _ in range(12):
                if c.ge_type(selected) != 255 and c.ge_view() == 19 and not c.ge_board_group():
                    break
                c.ge_turn(1)
                selected = c.ge_selected()
            self.assertNotEqual(c.ge_type(selected), 255)
            before = c.ge_actual_enabled(selected)
            c.ge_foot()
            self.settle()
            self.assertEqual(c.ge_actual_enabled(selected), 1-before)

    def test_midi_song_waits_for_the_tuner_and_a_later_preset_wins(self):
        c=self.lib;self.install();c.ge_foot_hold();self.settle();c.ge_midi(0xb,0xb0,117,127);self.settle();self.assertEqual((self.at(),c.ge_view()),((0,0,0),14))
        c.ge_foot();self.arrive();self.assertEqual((self.at(),c.ge_view()),((1,0,2),15))
        c.ge_midi(0xb,0xb0,117,127);c.ge_midi(0xc,0xc0,1,0);self.settle();self.assertEqual((self.at(),c.ge_view()),((1,0,1),0))
    def test_midi_without_a_setlist_does_nothing(self):
        c=self.lib;self.js(['setPut',{**self.data,'songs':[],'order':[]}]);self.settle();before=(c.ge_view(),c.ge_current_preset())
        for n in range(114,119):self.cc(n,127)
        self.assertEqual((c.ge_view(),c.ge_current_preset()),before)
    def test_upload_while_home_is_painting_refreshes_without_reboot(self):
        c=self.lib;self.install();old_host=self.host
        updated=copy.deepcopy(self.data);updated['name']='New live set';updated['order'].append(7)
        writes=[]
        def interleaved(q):
            reply=old_host(q);c.ge_tick_draw()
            if q[:2] in (b'\x7e\x07',b'\x7e\x08'):
                writes.append(1)
                self.assertEqual(c.ge_set_count(),0)
                self.assertEqual(c.ge_song_name(),b'')
                c.ge_foot() # ignore navigation against an in-flight replacement
                self.assertEqual(c.ge_current_preset(),0)
            return reply
        self.host=interleaved
        try:self.js(['setPut',updated])
        finally:self.host=old_host
        self.assertTrue(writes);self.settle()
        self.assertEqual(c.ge_set_count(),4)
        self.assertEqual(c.ge_song_name(),b'FIRST SONG')
        self.assertEqual(self.js(['setGet'])[0],updated)
        self.assertEqual(c.ge_paint(),0)
    def test_para_song_selection_and_edit_return(self):
        # PARA turn picks a song, a press starts it; with none picked, a press opens the chain at its first block
        c=self.lib;self.install();c.ge_turn(1);c.ge_press();self.settle();self.assertEqual(c.ge_set_order(),1);self.assertEqual(c.ge_current_preset(),2)
        order=[c.ge_order(i) for i in range(9)]
        c.ge_press();self.assertEqual((c.ge_view(),c.ge_selected()),(0,order[0]))
        c.ge_turn(-1);self.assertEqual(c.ge_view(),15);self.assertEqual(c.ge_set_order(),1);self.assertEqual(c.ge_paint(),0)
    def test_hold_can_open_tuner_without_advancing_part(self):
        c=self.lib;self.install();c.ge_set_global(1,0);c.ge_foot_hold();self.settle()
        self.assertEqual(c.ge_view(),14);self.assertEqual((c.ge_set_order(),c.ge_set_part()),(0,0))
        c.ge_foot();self.settle();self.assertEqual(c.ge_view(),15);self.assertEqual(c.ge_current_preset(),0)
        c.ge_foot();self.settle();self.assertEqual(c.ge_set_part(),1)
    def test_missing_preset_does_not_advance_or_replace_sound(self):
        c=self.lib;self.data['songs'][0]['parts'][1]['preset']=59;self.install()
        revision=c.ge_actual_revision();c.ge_foot();self.settle()
        self.assertEqual(c.ge_current_preset(),0);self.assertEqual(c.ge_set_part(),0);self.assertEqual(c.ge_set_error(),1);self.assertEqual(c.ge_actual_revision(),revision)
    def test_hold_setting_on_pedal_and_persistence(self):
        c=self.lib;self.install();self.assertEqual(c.ge_set_hold(),0)
        c.ge_long_press();settings_nav.set_value(c,settings_nav.HOLD,1);settings_nav.leave(c);self.settle()
        self.assertEqual(c.ge_set_hold(),1);c.ge_reboot();self.settle();self.assertEqual(c.ge_set_hold(),1);self.assertEqual(c.ge_view(),15)
    def test_hold_back_on_chain_steps_to_previous_part(self):
        """FOOTSWITCH -> HOLD = BACK with LIST = SETLIST: a hold on the chain goes to the previous part (the view stays
        on the chain); HOLD = TUNER opens the tuner there and leaves the part."""
        c=self.lib;self.install();c.ge_set_global(1,1);c.ge_set_global(2,1)
        c.ge_foot();self.settle();c.ge_foot();self.settle();self.assertEqual((c.ge_set_order(),c.ge_set_part(),c.ge_current_preset()),(1,0,2))
        c.ge_press();self.assertEqual(c.ge_view(),0)
        c.ge_foot_hold();self.settle();self.assertEqual(c.ge_view(),0)
        self.assertEqual((c.ge_set_order(),c.ge_set_part(),c.ge_current_preset()),(0,1,1))
        c.ge_set_global(1,0);c.ge_foot_hold();self.settle();self.assertEqual(c.ge_view(),14);self.assertEqual((c.ge_set_order(),c.ge_set_part()),(0,1))
        c.ge_foot();self.settle();self.assertEqual(c.ge_view(),0)
    def test_backup_restore_includes_songs(self):
        self.install();p=str(ROOT/'build/setlist-test.frostbackup');self.js(['backup',p]);changed=copy.deepcopy(self.data);changed['name']='Other set'
        self.js(['setPut',changed]);self.assertEqual(self.js(['setGet'])[0]['name'],'Other set');self.js(['restore',p]);self.assertEqual(self.js(['setGet'])[0],self.data)
    def test_global_save_power_cuts_keep_complete_song_library(self):
        c=self.lib
        for cut in (1,2,3,4):
            for partial in (0,60,2048):
                c.ge_init();self.settle()
                for i in (0,1,2):c.ge_flash_save(i);self.settle()
                self.install();c.ge_flash_cut(cut,partial);c.ge_set_global(1,0)
                c.ge_flash_cut(0,0);c.ge_reboot();self.settle()
                self.assertEqual(self.js(['setGet'])[0],self.data,(cut,partial))
                self.assertEqual(c.ge_set_count(),3)
                self.assertIn(c.ge_set_hold(),(0,1,2))
    def test_malformed_song_with_valid_crcs_is_not_activated(self):
        c=self.lib;self.install();self.js(['setDamage']);c.ge_reboot();self.settle()
        self.assertEqual(c.ge_set_count(),0);self.assertEqual(c.ge_view(),15);self.assertEqual(c.ge_paint(),0)
    def test_older_backup_does_not_erase_setlist(self):
        self.install();p=ROOT/'build/setlist-old-backup.frostbackup';self.js(['backup',str(p)])
        backup=json.loads(p.read_text());backup['files']=[f for f in backup['files'] if f['kind']!='glb'];p.write_text(json.dumps(backup),encoding='utf-8')
        self.js(['restore',str(p)]);self.assertEqual(self.js(['setGet'])[0],self.data)
    def test_format_validation_in_node(self):
        subprocess.run(['node',str(ROOT/'tests/js/setlist.mjs')],cwd=ROOT,check=True,capture_output=True,text=True)

class SetlistUSBTests(SetlistTests):
    usb = True


if __name__=='__main__':unittest.main()
