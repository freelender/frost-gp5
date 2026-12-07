"""Route-write copy in LARGE RAM (firmware/protocol/route_large.c) against the flash
originals: two identical fixtures receive the same random 0x7f42 sequences (valid,
replayed, stale, busy, malformed and refused routes, with fades run between them);
every reply byte and the chain/protocol route state must match."""
import ctypes as ct
import os
from pathlib import Path
import random
import struct
import sys
import unittest
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
from host import build
sys.path.insert(0,str(ROOT/'tests'))
import frost_layout as L

TYPES=[L.EMPTY,0,1,2,3,9,10,11,17,19,22,42,46]   # empty, simple, overlay, delay/reverb/modulation classes


class RouteLargeTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.c=c=ct.CDLL(str(build(ROOT/('build/route_large'+('.dll' if os.name=='nt' else '.so')),ROOT/'tests/library_host.c',flags=['-DFROST_NO_TAILS'])))
        c.lib_route_write.restype=ct.POINTER(ct.c_uint8)
        c.lib_route_write.argtypes=[ct.c_uint,ct.c_uint,ct.POINTER(ct.c_uint8),ct.c_uint]
        c.lib_process.argtypes=[ct.c_uint,ct.POINTER(ct.c_float),ct.POINTER(ct.c_float),ct.c_uint,ct.c_uint]

    def send(self,large,p):
        a=(ct.c_uint8*max(1,len(p)))(*p)
        r=self.c.lib_route_write(large,large,a,len(p))
        return bytes(r[i] for i in range(L.ROUTE_REPLY))

    def state(self,c):
        f=self.c.lib_route_state
        return ([f(c,w,i) for w in (0,1,2,3) for i in range(L.N)]+[f(c,w,0) for w in range(4,13)]+
                [f(c,13,i) for i in range(8)])

    def run_blocks(self,n):
        x=(ct.c_float*64)();y=(ct.c_float*64)()
        for _ in range(n):
            for c in (0,1):self.c.lib_process(c,x,y,64,64)

    def request(self,rng,token,revision):
        types=[rng.choice(TYPES) for _ in range(L.N)]
        order=list(range(L.N))
        if rng.random()<0.3:rng.shuffle(order)
        if rng.random()<0.05:order[0]=order[1]                     # invalid order
        pre=rng.choice([0,3,L.N,L.N+1])
        version=1 if rng.random()>0.05 else 2
        p=struct.pack('<HH4I%dB'%(2*L.N),0x7f42,L.ROUTE_WRITE,version,token,revision,pre,*types,*order)+bytes(L.ROUTE_PAD)
        r=rng.random()
        if r<0.04:p=p[:-1]                                         # short frame
        elif r<0.07:p=bytes([0x43])+p[1:]                          # wrong command byte
        return p

    def test_copy_matches_original(self):
        seen=set()
        for seed in range(6):
            rng=random.Random(0x7f42+seed)
            for c in (0,1):self.c.lib_init(c)
            token=1000
            self.assertEqual(self.state(0),self.state(1))
            for step in range(160):
                revision=self.c.lib_revision(0)
                if rng.random()<0.15:revision+=rng.choice([1,-1])       # stale revision
                if rng.random()<0.1:token-=1                             # retry: replay or reused id
                else:token+=1
                if rng.random()<0.03:token=0
                p=self.request(rng,token & 0xffffffff,revision & 0xffffffff)
                if rng.random()<0.1 and step:p=last                       # exact retry
                last=p
                a=self.send(0,p);b=self.send(1,p)
                self.assertEqual(a,b,(seed,step));seen.add(struct.unpack_from('<I',a,12)[0])
                self.assertEqual(self.state(0),self.state(1),(seed,step))
                if rng.random()<0.6:self.run_blocks(rng.choice([1,2,6]))  # some writes arrive mid-fade (BUSY)
                self.assertEqual(self.state(0),self.state(1),(seed,step))
        # accepted, replayed, bad frame, bad version, bad id, stale, busy, bad route
        self.assertLessEqual({15,1,2,3,4,7,12,13},seen,sorted(seen))


if __name__=='__main__':
    unittest.main()
