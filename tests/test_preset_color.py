"""Board colors through the actual pedal UI, preset writer and 7E 25 host path."""
import ctypes as ct
import struct
import unittest
import zlib
import settings_nav as N
import test_flash_presets
import pedal_files as PF
import frost_store as FS
from pathlib import Path
from host import build

PRESETS, CONFIRM, CARD, PALETTE = 3, 4, 12, 21


class PresetColorTests(unittest.TestCase):
    usb = False

    @classmethod
    def setUpClass(cls):
        if cls.usb:
            root = Path(__file__).resolve().parents[1]
            cls.lib = ct.CDLL(str(build(root/'build/preset_color_usb.so',
                                        root/'tests/slot_editor_host.c',
                                        includes=[root/'tests/stubs'],
                                        flags=['-DFROST_TEST_USB_MONITOR=1'])))
            cls.lib.ge_host.argtypes = [ct.POINTER(ct.c_uint8), ct.c_uint,
                                        ct.POINTER(ct.c_uint8)]
            cls.lib.ge_actual_value.restype = ct.c_float
            cls.lib.ge_preset_record.argtypes = [ct.c_uint, ct.POINTER(ct.c_uint8)]
        else:
            test_flash_presets.FlashPresetTests.setUpClass.__func__(cls)
        cls.lib.ge_home_label.restype = ct.c_char_p
        cls.lib.ge_message.restype = ct.c_char_p
    def settle(self,n=300):
        c=self.lib
        c.ge_paint()
        for i in range(n):
            c.ge_pump(1)
            if i>=30 and c.ge_ready():
                c.ge_paint()
                if c.ge_ready():
                    return
        self.fail("controller did not settle")
    host = test_flash_presets.FlashPresetTests.host
    def record(self,i):
        b=(ct.c_uint8*512)()
        n=self.lib.ge_preset_record(i,b)
        return bytes(b[:n]) if n else None
    chain = test_flash_presets.FlashPresetTests.chain

    def setUp(self):
        self.lib.ge_init()
        self.settle()

    def save(self, i):
        self.assertEqual(self.lib.ge_flash_save(i), 1)
        self.settle()
        r = self.record(i)
        self.assertEqual(r[:4], b'FP\x04\x09')
        return r

    def read(self, i):
        r = self.host([0x7e, 0x25, i])
        self.assertEqual(r[:4], bytes([0x7e, 0x25, 1, i]))
        self.assertEqual(len(r), 10)
        return r[4], r[5], r[6:10]

    def write(self, i, color, crc):
        return self.host([0x7e, 0x25, i, color, *crc])[2]

    def expect_record(self, r, color):
        b = bytearray(r)
        b[31] = (b[31] & 1) | ((64 + color) << 1 if color else 0)
        struct.pack_into('<I', b, len(b)-4, zlib.crc32(b[:-4]))
        return bytes(b)

    def mode(self):
        c = self.lib
        c.ge_pump(80); c.ge_paint(); c.ge_pump(25); c.ge_paint()
        c.ge_long_press()
        N.set_value(c, N.HOME, 2)
        N.leave(c)
        self.settle()
        self.card()
    def card(self):
        c=self.lib
        for _ in range(16):
            if c.ge_view() == CARD: return
            c.ge_turn(1)
        self.fail('preset card not found')

    def palette(self, i=0):
        c = self.lib
        self.mode()
        c.ge_press()
        self.assertEqual(c.ge_view(), PRESETS)
        for _ in range(62):
            if c.ge_preset_choice() == i: break
            c.ge_turn(1)
        self.assertEqual(c.ge_preset_choice(), i)
        c.ge_press()
        self.assertEqual(c.ge_view(), CONFIRM)
        c.ge_turn(-1)
        self.assertEqual(c.ge_preset_action(), 4)
        c.ge_press()
        self.assertEqual(c.ge_view(), PALETTE)

    def test_wire_capability_compare_and_save_unsaved_live_edits(self):
        c = self.lib
        self.assertEqual(c.ge_type_change(8,0),1)
        self.settle()
        self.assertEqual(c.ge_actual_type(8),0)
        c.ge_set_ctl_mask(0x101)
        a = self.save(0)
        b = self.save(1)
        self.assertEqual(self.host([0x7e,0x25]), bytes([0x7e,0x25,1,0x43,0x4c,16]))
        self.assertEqual(c.ge_flash_load(0), 1)
        self.settle()
        c.ge_queue_raw(1,0,1750)
        self.settle()
        before = self.chain()
        self.assertTrue(c.ge_changed())
        self.assertEqual(self.read(0), (0,0,a[-4:]))
        self.assertEqual(self.write(0,13,a[-4:]),1)
        self.assertEqual(self.read(0)[1],1)
        self.assertEqual(self.write(1,5,b[-4:]),0)
        self.settle()
        expected = self.expect_record(a,13)
        self.assertEqual(self.record(0),expected)
        self.assertEqual(self.read(0),(13,0,expected[-4:]))
        self.assertEqual(self.record(1),b)
        self.assertEqual(self.chain(),before)
        self.assertTrue(c.ge_changed())
        self.assertEqual(c.ge_current_preset(),0)
        self.assertEqual(c.ge_ctl_mask(),0x101)
        self.assertEqual(self.write(0,2,a[-4:]),0)
        self.assertEqual(self.write(0,16,expected[-4:]),0)
        self.assertEqual(self.write(60,2,expected[-4:]),0)
        ops=c.ge_flash_ops()
        self.assertEqual(self.write(0,13,expected[-4:]),1)
        self.assertEqual(c.ge_flash_ops(),ops)
        self.assertEqual(self.read(0)[1],0)
        # An actual new sound / CTL save and rename must not erase the color.
        c.ge_set_ctl_mask(0x100)
        self.assertEqual(self.host([0x7e,0x20,0,*b'MY COLOR'])[2],1)
        self.settle()
        after=self.record(0)
        self.assertEqual(after[4:12],b'MY COLOR')
        self.assertEqual(after[30] | (after[31]&1)<<8,0x100)
        self.assertEqual(self.read(0)[0],13)
        self.assertEqual(c.ge_flash_load(0),1)
        self.settle()
        self.assertEqual(c.ge_ctl_mask(),0x100)
        c.ge_reboot()
        self.settle()
        self.assertEqual(self.record(0),after)
        self.assertEqual(self.read(0),(13,0,after[-4:]))
        self.assertEqual(self.write(0,0,after[-4:]),1)
        self.settle()
        self.assertEqual(self.record(0),self.expect_record(after,0))

    def test_actual_menu_preview_cancel_and_save(self):
        c=self.lib
        r=self.save(0)
        self.palette()
        c.ge_turn(8)
        c.ge_paint()
        frame=[c.ge_pixel(i) for i in range(12800)]
        # Yellow, quantized RGB565. Background fills the real screen.
        yellow=(245>>3)<<11 | (215>>2)<<5 | (67>>3)
        self.assertGreater(frame.count(yellow),6000)
        c.ge_foot()
        self.assertEqual(c.ge_view(),CONFIRM)
        self.assertEqual(self.record(0),r)
        c.ge_press()
        self.assertEqual(c.ge_view(),PALETTE)
        c.ge_turn(8)
        c.ge_press()
        self.settle()
        self.assertEqual(c.ge_view(),PRESETS)
        self.assertEqual(self.record(0),self.expect_record(r,8))
        c.ge_foot()
        self.settle()
        self.card()
        self.assertEqual(c.ge_view(),CARD)
        c.ge_paint()
        frame=[c.ge_pixel(i) for i in range(12800)]
        self.assertGreater(frame.count(yellow),6000)
        c.ge_foot()
        self.settle()
        c.ge_paint()
        self.assertLess([c.ge_pixel(i) for i in range(12800)].count(yellow),100)

    def test_color_failure_retry_through_menu(self):
        c = self.lib
        original = self.save(0)
        self.palette()
        c.ge_turn(8)
        c.ge_flash_cut(1, 0)
        c.ge_press()
        self.settle()
        self.assertEqual(c.ge_view(), PRESETS)
        self.assertEqual(self.record(0), original)
        self.assertEqual(self.read(0), (0, 0, original[-4:]))
        self.assertEqual(c.ge_capture_error(), 1)
        self.assertEqual(c.ge_message(), b'SAVE FAILED')
        c.ge_flash_cut(0, 0)
        # Rejected and no-op metadata requests cannot clear a real failure.
        self.assertEqual(self.write(0, 8, b'\0'*4), 0)
        self.assertEqual(self.write(0, 0, original[-4:]), 1)
        self.assertEqual(c.ge_capture_error(), 1)
        # Reopen the actual COLOR menu without reloading the preset.
        c.ge_press()
        self.assertEqual(c.ge_view(), CONFIRM)
        c.ge_turn(-1)
        self.assertEqual(c.ge_preset_action(), 4)
        c.ge_press()
        self.assertEqual(c.ge_view(), PALETTE)
        c.ge_turn(8)
        c.ge_press()
        self.settle()
        expected = self.expect_record(original, 8)
        self.assertEqual(self.record(0), expected)
        self.assertEqual(self.read(0), (8, 0, expected[-4:]))
        self.assertEqual(c.ge_capture_error(), 0)
        self.assertEqual(c.ge_message(), b'')
        c.ge_foot()
        self.settle()
        self.card()
        self.assertEqual(c.ge_message(), b'')
        # A later genuinely failed write must still raise the error.
        c.ge_flash_cut(1, 0)
        self.assertEqual(self.write(0, 5, expected[-4:]), 1)
        self.settle()
        self.assertEqual(self.record(0), expected)
        self.assertEqual(c.ge_capture_error(), 1)
        self.assertEqual(c.ge_message(), b'SAVE FAILED')
        c.ge_flash_cut(0, 0)
        self.assertEqual(self.write(0, 5, expected[-4:]), 1)
        self.settle()
        self.assertEqual(self.record(0), self.expect_record(expected, 5))
        self.assertEqual(c.ge_capture_error(), 0)
        self.assertEqual(c.ge_message(), b'')

    def test_no_empty_or_recent_host_writes(self):
        c=self.lib
        a=self.save(0)
        self.assertEqual(self.host([0x7e,0x25,1]),b'\x7e\x25\0')
        self.assertEqual(self.write(1,2,a[-4:]),0)
        c.ge_host_wrote()
        self.assertEqual(self.read(0)[1],1)
        self.assertEqual(self.write(0,2,a[-4:]),0)
        self.assertEqual(self.record(0),a)
        c.ge_advance(2500)
        self.settle()
        self.assertEqual(self.write(0,2,a[-4:]),1)
        self.settle()
        self.assertEqual(self.record(0),self.expect_record(a,2))

    def test_legacy_unsupported_and_stale_menu_never_overwrites(self):
        c=self.lib
        a=self.save(0)
        legacy=bytearray(a)
        legacy[2]=3
        legacy[31]=(legacy[31]&1)|0x9a
        struct.pack_into('<I',legacy,len(legacy)-4,zlib.crc32(legacy[:-4]))
        store=FS.Store(PF.Pedal(lambda q: self.host(q)))
        group=bytearray(store.read_group('pst',0))
        group[:len(legacy)]=legacy
        store.write_group('pst',0,group)
        c.ge_advance(2500)
        self.settle()
        self.assertEqual(self.record(0),bytes(legacy))
        self.assertEqual(self.host([0x7e,0x25,0]),b'\x7e\x25\0')
        self.assertEqual(self.write(0,8,legacy[-4:]),0)
        # The legacy record still recalls with CTL only and can be resaved native.
        self.assertEqual(c.ge_flash_load(0),1)
        self.settle()
        self.assertEqual(c.ge_ctl_mask(),(legacy[30] | ((legacy[31]&1)<<8)))
        a=self.save(0)
        self.palette()
        # A different metadata writer stores a newer record during preview.
        self.assertEqual(self.write(0,3,a[-4:]),1)
        self.settle()
        c.ge_turn(8)
        c.ge_press()
        self.assertEqual(c.ge_view(),PALETTE)
        self.assertEqual(self.record(0),self.expect_record(a,3))
        c.ge_foot()
        self.assertEqual(c.ge_view(),CONFIRM)

    def test_palette_quantized_text_contrast(self):
        c=self.lib
        def luminance(rgb):
            values=[((rgb>>11)&31)/31,((rgb>>5)&63)/63,(rgb&31)/31]
            values=[v/12.92 if v<=.04045 else ((v+.055)/1.055)**2.4 for v in values]
            return sum(v*w for v,w in zip(values,(.2126,.7152,.0722)))
        for i in range(16):
            bg,ink=c.ge_color_palette_bg(i),c.ge_color_palette_ink(i)
            a,b=sorted([luminance(bg),luminance(ink)])
            self.assertGreaterEqual((b+.05)/(a+.05),4.5,i)

    def test_power_loss_color_only_retains_valid_preset(self):
        c=self.lib
        a=self.save(0)
        b=self.expect_record(a,5)
        c.ge_flash_cut(0,0)
        self.assertEqual(self.write(0,5,a[-4:]),1)
        self.settle()
        self.assertEqual(self.record(0),b)
        ops=c.ge_flash_ops()
        self.assertGreater(ops,2)
        seen=set()
        for cut in range(1,ops+1):
            for part in (0,60):
                c.ge_init()
                self.settle()
                self.assertEqual(self.save(0),a)
                c.ge_flash_cut(cut,part)
                self.write(0,5,a[-4:])
                c.ge_pump(100)
                c.ge_flash_cut(0,0)
                c.ge_reboot()
                self.settle()
                r=self.record(0)
                self.assertIn(r,(a,b))
                seen.add(r)
        self.assertEqual(seen,{a,b})


class PresetColorUSBTests(PresetColorTests):
    usb = True


if __name__=='__main__':
    unittest.main()
