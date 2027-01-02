"""Native screen gear art coverage (no physical pedal, no firmware writes)."""
import ctypes as ct
import json
from pathlib import Path
import unittest
from tools.host import build
import settings_nav as N

ROOT=Path(__file__).resolve().parents[1]

class GearArtTests(unittest.TestCase):
    usb=False
    @classmethod
    def setUpClass(cls):
        cls.c=ct.CDLL(str(build(ROOT/('build/gear_art_usb.so' if cls.usb else 'build/gear_art.so'),ROOT/'tests/slot_editor_host.c',includes=[ROOT/'tests/stubs'],flags=['-DFROST_TEST_USB_MONITOR=1'] if cls.usb else [])))
        cls.c.ge_gear_capture_shape.argtypes=[ct.c_char_p]
        cls.c.ge_gear_cab_shape.argtypes=[ct.c_char_p]
    def pixels(self):
        return tuple(self.c.ge_pixel(i) for i in range(12800))
    def test_every_catalog_model_fits_and_indicates_state(self):
        c=self.c
        catalog=json.loads((ROOT/'web/effects-48k.json').read_text())['effects']
        for k,e in catalog.items():
            t=int(k)
            with self.subTest(model=e['short']):
                self.assertLess(c.ge_gear_shape(t),23)
                for scale in (1,2):
                    c.ge_gear_art(t,0,scale);off=self.pixels()
                    c.ge_gear_art(t,1,scale);on=self.pixels()
                    self.assertGreater(len(set(on)),3)
                    # Cabinet IR is passive artwork: on/off remains in its enclosing card.
                    if e['short']!='IR':self.assertNotEqual(on,off)
                    bg=on[-1]
                    self.assertTrue(all(p==bg for i,p in enumerate(on) if not (4<=i%160<4+32*scale and 8<=i//160<8+32*scale)))
    def test_named_equipment_profiles(self):
        c=self.c
        self.assertNotEqual(c.ge_gear_shape(9),c.ge_gear_shape(10)) # TS vs Boss
        self.assertNotEqual(c.ge_gear_shape(67),c.ge_gear_shape(9)) # wah vs stompbox
        self.assertNotEqual(c.ge_gear_shape(49),c.ge_gear_shape(45)) # British head vs Fender combo
        self.assertEqual(c.ge_gear_capture_shape(b'JCM800'),c.ge_gear_shape(49))
        self.assertEqual(c.ge_gear_capture_shape(b'AC30'),c.ge_gear_shape(47))
        self.assertEqual(c.ge_gear_capture_shape(b'FENDER TWIN'),c.ge_gear_shape(46))
        self.assertEqual(c.ge_gear_capture_shape(b'UNRECOGNIZED'),c.ge_gear_shape(33))
        self.assertNotEqual(c.ge_gear_cab_shape(b'1X12'),c.ge_gear_cab_shape(b'2X12'))
        self.assertNotEqual(c.ge_gear_cab_shape(b'2X12'),c.ge_gear_cab_shape(b'4X12'))
        self.assertNotEqual(c.ge_gear_color(9),c.ge_gear_color(14))
        self.assertEqual(c.ge_gear_shape(123),c.ge_gear_shape(20)) # new PLATE uses an explicit rack design
        self.assertNotEqual(c.ge_gear_color(123),0)

    def test_artwork_setting_persists_in_board_and_stomp_without_audio_change(self):
        c=self.c
        def settle():
            c.ge_pump(80);c.ge_paint();c.ge_pump(25);c.ge_paint()
        def state():
            return (c.ge_current_preset(),tuple(c.ge_type(i) for i in range(9)),
                    tuple(c.ge_actual_enabled(i) for i in range(9)),c.ge_dsp_global_flags())
        for mode,view in ((1,13),(2,19)):
            with self.subTest(mode=mode):
                c.ge_init();settle();self.assertEqual(c.ge_artwork_on(),1)
                c.ge_long_press();N.set_value(c,N.HOME,mode);N.leave(c);settle()
                self.assertEqual(c.ge_view(),view)
                c.ge_select(0);settle();art=self.pixels();before=state()
                c.ge_long_press();N.set_value(c,N.ARTWORK,1);N.leave(c);settle()
                c.ge_select(0);settle()
                self.assertEqual(c.ge_artwork_on(),0);self.assertEqual(c.ge_bypass_glb_byte(51)&8,8)
                self.assertEqual(state(),before);plain=self.pixels();self.assertNotEqual(art,plain)
                c.ge_reboot();settle();self.assertEqual(c.ge_artwork_on(),0);self.assertEqual(c.ge_view(),view)
                c.ge_select(0);settle();self.assertEqual(self.pixels(),plain)
                before=state()
                c.ge_long_press();N.set_value(c,N.ARTWORK,1);N.leave(c);settle()
                c.ge_select(0);settle();self.assertEqual(c.ge_artwork_on(),1)
                self.assertEqual(c.ge_bypass_glb_byte(51)&8,0);self.assertEqual(state(),before)
                self.assertEqual(self.pixels(),art)
                c.ge_reboot();settle();self.assertEqual(c.ge_artwork_on(),1)

class GearArtUSBTests(GearArtTests):
    usb=True

if __name__=='__main__':unittest.main()
