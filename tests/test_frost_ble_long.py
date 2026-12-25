"""Longer BLE packets (firmware/controller/frost_ble_long.h) and their place in ble.c (tools/media_compat.py)."""
import ctypes as ct
import os
import random
import subprocess
import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
import media_compat as mc

MEDIA = ROOT / '.deps/OpenGP5Media/platform/nds32/bt/ble.c'


class Long(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        out = ROOT / ('build/frost_ble_long' + ('.dll' if os.name == 'nt' else '.so')); out.parent.mkdir(exist_ok=True)
        subprocess.run([os.environ.get('CC', 'cc'), '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', '-shared', '-fPIC',
                        str(ROOT / 'tests/frost_ble_long_host.c'), '-o', str(out)], check=True)
        cls.c = ct.CDLL(str(out))

    def setUp(self): self.c.reset(); self.b = ct.create_string_buffer(400)
    def take(self): n = self.c.take(self.b); return (self.b.raw[0], self.b.raw[1:n]) if n else None
    def packets(self):
        r = []
        while (p := self.take()): r.append(p)
        return r

    def length(self, octets, us):
        r = ct.create_string_buffer(9); self.c.length(bytes((0x14,)) + octets.to_bytes(2, 'little') + us.to_bytes(2, 'little') + bytes(4), r); return r.raw

    def test_an_old_central_gets_what_it_got(self):
        d = bytes(range(23)); self.assertEqual(self.c.value(), 20); self.assertTrue(self.c.message(4, d, 23))
        self.assertEqual(self.packets(), [(2, bytes((23, 0, 4, 0)) + d)])

    def test_a_whole_answer_in_one_packet(self):
        r = self.length(251, 2120); self.assertEqual(r, bytes((0x15, 27, 0, 0x48, 1, 156, 0)) + (170 * 8).to_bytes(2, 'little'))
        self.assertEqual((self.c.mtu(517), self.c.value(), self.c.pdu()), (152, 149, 156))
        d = bytes(range(144)); self.assertTrue(self.c.message(4, d, 144)); self.assertEqual(self.packets(), [(2, bytes((144, 0, 4, 0)) + d)])

    def test_the_central_s_time_and_length_are_kept(self):
        for octets, us, most in ((100, 2120, 100), (251, 328, 27), (251, (60 + 14) * 8, 60), (10, 80, 27), (27, 328, 27)):
            self.length(octets, us); self.assertEqual(self.c.pdu(), most)

    def test_a_big_mtu_without_longer_packets(self):
        self.c.mtu(200); d = bytes(range(150)); self.assertTrue(self.c.message(4, d, 150)); p = self.packets()
        self.assertEqual([(l, len(x)) for l, x in p], [(2, 27)] + [(1, 27)] * 4 + [(1, 19)])
        self.assertEqual(b''.join(x for _, x in p), bytes((150, 0, 4, 0)) + d)

    def test_a_full_queue_takes_all_or_nothing(self):
        d = bytes(150); n = 0
        while self.c.message(4, d, 150): n += 1
        self.assertEqual(n, 5); before = self.c.used(); self.assertFalse(self.c.message(4, d, 150)); self.assertEqual(self.c.used(), before)
        self.c.reset(); self.assertEqual(sum(self.c.add(2, bytes(27), 27) for _ in range(40)), 32)
        self.assertFalse(self.c.message(4, bytes(153), 153))

    def test_a_long_packet_goes_alone(self):
        self.length(251, 2120); self.c.message(4, bytes(100), 100); self.c.message(4, bytes(5), 5)
        self.assertEqual((self.c.next(0, 0), self.c.next(1, 0)), (1, 0)); self.take()
        self.assertEqual((self.c.next(1, 1), self.c.next(1, 0), self.c.next(0, 1)), (0, 1, 1)); self.take(); self.assertEqual(self.c.next(0, 0), 0)

    def test_messages_in_pieces(self):
        out = ct.create_string_buffer(400); whole = bytes((40, 0, 4, 0)) + bytes(range(40))
        def into(llid, d): n = self.c.__getattr__('in')(llid, d, len(d), out); return out.raw[:n]
        self.assertEqual(into(2, bytes((3, 0, 4, 0, 1, 2, 3))), bytes((3, 0, 4, 0, 1, 2, 3)))
        self.assertEqual([into(2, whole[:27]), into(1, whole[27:])], [b'', whole])
        self.assertEqual(into(1, b'abc'), b'')                                                       # nothing begun
        into(2, whole[:27]); self.assertEqual(into(1, bytes(27)), b''); self.assertEqual(into(1, whole[27:]), b'')   # too much
        into(2, whole[:27]); self.assertEqual(into(2, bytes((1, 0, 4, 0, 9))), bytes((1, 0, 4, 0, 9)))            # a new one
        self.assertEqual(into(2, bytes((250, 0, 4, 0)) + bytes(23)), b''); self.assertEqual(into(1, bytes(27)), b'')
        self.assertEqual(into(2, b'\1\0'), b'')

    def test_any_order_keeps_the_bytes(self):
        r = random.Random(5); sent = []; got = []
        for _ in range(4000):
            if r.random() < .5:
                d = bytes(r.randrange(256) for _ in range(r.randrange(1, 153)))
                if self.c.message(4, d, len(d)): sent.append(bytes((len(d), 0, 4, 0)) + d)
            elif (p := self.take()):
                if p[0] == 2: got.append(p[1])
                else: got[-1] += p[1]
        for l, x in self.packets():
            if l == 2: got.append(x)
            else: got[-1] += x
        self.assertEqual(sent, got)

    @unittest.skipUnless(MEDIA.exists(), 'no .deps/OpenGP5Media')
    def test_in_ble_c(self):
        s = mc.adapt('bt/ble.c', MEDIA.read_text(encoding='utf-8')); s = mc.long_packets(mc.beside(mc.own(mc.own_name('bt/ble.c', s))))
        for gone in ('txq', 'TXQ', 'n > 20u', 'sizeof ox', 'r[1] = 23'): self.assertNotIn(gone, s)
        arm = s[s.index('static void arm_now(void)'):]; arm = arm[:arm.index('\n}')]
        self.assertLess(arm.index('return; }'), arm.index('tx_service();'))     # only once the event has its slots
        self.assertLess(arm.index('tx_service();'), arm.index('ev.armed = 1'))


if __name__ == '__main__': unittest.main()
