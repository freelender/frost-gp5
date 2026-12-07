"""Optional actual-ARM regression checks; no device IO or physical timing.
Set FROST_RV6_CLEAR_ELF and FROST_RV6_BASELINE_ELF to the candidate/base DSP ELFs.
"""
import os
from pathlib import Path
import random
import struct
import sys
import unittest

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
CANDIDATE=os.environ.get('FROST_RV6_CLEAR_ELF')
BASELINE=os.environ.get('FROST_RV6_BASELINE_ELF')

@unittest.skipUnless(CANDIDATE and BASELINE,'set RV6 candidate and baseline ELF paths')
class Rv6ClearTests(unittest.TestCase):
    def target(self,path):
        from emulate_gp5_startup import Target
        t=Target(Path(path));self.assertTrue(t.boot()['reached_audio_poll']);return t

    def call(self,t,name,*args):
        r=t.call(name,*args);self.assertTrue(r['returned'],r)

    def test_fresh_and_warm_blocks_execute_only_large_code(self):
        t=self.target(CANDIDATE);u=t.uc
        ws,state,x,y,p=0x1001a800,0x20008000,0x20008400,0x20008c00,0x20009400
        u.mem_write(state,struct.pack('<I',ws));u.mem_write(ws,b'\xa5'*11292)
        flash=[];track=[False]
        def hook(uc,addr,size,ctx):
            if track[0] and addr<0x10000000:flash.append(addr)
        u.hook_add(t.unicorn.UC_HOOK_CODE,hook)
        for mode in range(5):
            self.call(t,'rv6_reset',state)
            for n in (64,64):
                u.mem_write(x,bytes(4*n));u.mem_write(p,struct.pack('<4f',20,36,60,mode))
                sp=u.reg_read(t.arm.UC_ARM_REG_SP);u.mem_write(sp,struct.pack('<I',p))
                track[0]=True;self.call(t,'frost_16_rv6_block',state,x,y,n);track[0]=False
        self.assertEqual(flash,[],'RV6 block called flash-resident code')

    def test_first_block_mode_changes_and_warm_blocks_are_bit_exact(self):
        targets=[self.target(p) for p in (BASELINE,CANDIDATE)]
        ws,state,x,y,p=0x1001a800,0x20008000,0x20008400,0x20008c00,0x20009400
        rng=random.Random(601206)
        for t in targets:
            t.uc.mem_write(state,struct.pack('<I',ws));t.uc.mem_write(ws,b'\xa5'*11292)
        for mode in range(5):
            for t in targets:self.call(t,'rv6_reset',state)
            for next_mode,n in [(mode,0),(mode,64),(mode,64),((mode+1)%5,1),((mode+1)%5,65)]:
                with self.subTest(mode=mode,next_mode=next_mode,count=n):
                    raw=struct.pack('<%df'%n,*[rng.uniform(-.35,.35) for _ in range(n)]) if n else bytes(4)
                    results=[]
                    for t in targets:
                        u=t.uc;u.mem_write(x,raw);u.mem_write(y,b'\xad'*max(4,n*4));u.mem_write(p,struct.pack('<4f',20,36,60,next_mode))
                        sp=u.reg_read(t.arm.UC_ARM_REG_SP);u.mem_write(sp,struct.pack('<I',p))
                        self.call(t,'frost_16_rv6_block',state,x,y,n)
                        self.assertEqual(u.reg_read(t.arm.UC_ARM_REG_SP),sp)
                        results.append((bytes(u.mem_read(y,n*4)),bytes(u.mem_read(ws,11292))))
                    self.assertEqual(results[0],results[1])

if __name__=='__main__':unittest.main()
