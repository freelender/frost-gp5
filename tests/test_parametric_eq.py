"""Three-band PEQ response, shelf mapping, storage and streaming contracts."""
import itertools
import json
import math
from pathlib import Path
import unittest
import test_effect_library as libtests
PEQ=117
DEFAULTS=[0,71,250,0,71,1000,0,71,4000,0]
class ParametricEqTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):libtests.LibraryTests.setUpClass.__func__(cls)
    chain=libtests.LibraryTests.chain
    run_=libtests.LibraryTests.run_
    render=libtests.LibraryTests.render
    def gain(self,type_,frequency,db=12,center=1000,q=.71,band=0,shelves=None):
        if shelves is None:shelves=0 if type_==0 else 3
        at=1+3*band;p={0:shelves,at:q*100 if type_==0 else type_-1,at+1:center,at+2:db}
        x=libtests.sine(frequency,48000,.001);y=self.render(PEQ,x,p)
        return 20*math.log10(libtests.rms(y[24000:])/libtests.rms(x[24000:]))
    def test_all_three_bells_center_width_and_reciprocal_cut(self):
        for band in range(3):
            for center in (40,1000,16000):
                for db in (-18,12,18):self.assertAlmostEqual(self.gain(0,center,db,center,band=band),db,delta=.12)
        self.assertGreater(self.gain(0,2000,q=.5),self.gain(0,2000,q=8)+3)
        self.assertAlmostEqual(self.gain(0,500,12),-self.gain(0,500,-12),delta=.05)
    def test_shelves_map_to_band_one_then_one_and_three_then_all(self):
        for shelves,mask in enumerate(((False,False,False),(True,False,False),(True,False,True),(True,True,True))):
            for band,shelf in enumerate(mask):
                at=1+3*band;p={0:shelves,at:0,at+1:1000,at+2:12}
                x=libtests.sine(40,48000,.001);y=self.render(PEQ,x,p)
                actual=20*math.log10(libtests.rms(y[24000:])/libtests.rms(x[24000:]))
                self.assertAlmostEqual(actual,12 if shelf else 0,delta=.12,msg=(shelves,band))
    def test_shelf_type_selects_low_high_and_has_fixed_smooth_q(self):
        for band in range(3):
            for type_,boosted,flat in ((1,40,16000),(2,16000,40)):
                self.assertAlmostEqual(self.gain(type_,boosted,band=band),12,delta=.12)
                self.assertAlmostEqual(self.gain(type_,flat,band=band),0,delta=.12)
                self.assertAlmostEqual(self.gain(type_,700,12,band=band)+self.gain(type_,700,-12,band=band),0,delta=.05)
    def test_flat_bands_are_transparent_and_do_not_change_neighbors(self):
        x=libtests.pluck(4096,a=.001)
        for shelves in range(4):
            y=self.render(PEQ,x,{0:shelves,1:0,4:1,7:0})
            self.assertLess(max(abs(a-b) for a,b in zip(x,y)),1e-6)
        base=self.render(PEQ,x,{0:0,4:125,5:1000,6:6})
        changed=self.render(PEQ,x,{0:2,1:1,2:20,4:125,5:1000,6:6,7:0,8:18000})
        self.assertEqual(base,changed)
    def test_extremes_stay_finite_and_decay(self):
        for type_,hz,db,q in itertools.product(range(3),(20,18000),(-18,18),(.25,10)):
            p={0:0 if type_==0 else 3}
            for band in range(3):p.update({1+3*band:q*100 if type_==0 else type_-1,2+3*band:hz,3+3*band:db})
            y=self.render(PEQ,[.00001]+[0.]*132300,p)
            self.assertTrue(all(math.isfinite(v) for v in y));self.assertLess(libtests.rms(y[-4096:]),1e-5)
    def test_live_controls_and_three_independent_bands(self):
        self.chain([PEQ]);self.run_([0.]*4096)
        for i in range(120):
            for p,v in ((0,i%4),(1,i%2),(2,20+(i*173)%17980),(3,-18+i%37),(4,25+i*5),(5,18000-(i*131)%17980),(7,(i+1)%2),(8,80+i*47)):
                self.assertEqual(self.c.lib_set(0,0,p,v),1)
            self.run_(libtests.sine(440,128,.00001))
        self.assertEqual(self.c.lib_faults(0),0)
        x=libtests.sine(1000,48000,.0001)
        y=self.render(PEQ,x,{0:0,2:1000,3:6,5:1000,6:6,8:1000,9:6})
        self.assertAlmostEqual(20*math.log10(libtests.rms(y[24000:])/libtests.rms(x[24000:])),18,delta=.1)
    def test_instances_bypass_and_tenth_parameter_preset(self):
        self.chain([PEQ,PEQ],params={0:{0:2,1:0,2:300,3:6,7:1,8:3000,9:-6},1:{0:3,7:0,8:3000,9:9}})
        self.run_([0.]*4096);self.assertEqual(self.c.lib_capture(0),1)
        self.c.lib_set(0,0,9,12);self.assertEqual(self.c.lib_target(0,1,9),9)
        self.assertEqual(self.c.lib_recall(0),1);self.run_([0.]*4096)
        self.assertEqual(self.c.lib_target(0,0,9),-6);self.assertEqual(self.c.lib_target(0,1,9),9)
        self.c.lib_enable(0,0,0);self.c.lib_enable(0,1,0);self.run_([0.]*4096)
        x=libtests.sine(1000,1024,.1)
        self.assertLess(max(abs(a-b) for a,b in zip(x,self.run_(x))),1e-6)
        self.assertEqual(self.c.lib_workspace(PEQ),0);self.assertEqual(self.c.lib_state_bytes(),160)
    def test_direct_block_and_sample_match_under_live_control_changes(self):
        for effect in (2,31,37,PEQ,118,119,120,121,122):
            for seed in (1,42,999):self.assertEqual(self.c.lib_block_entry_matches(effect,4097,seed),-1)
    def test_smaller_peqs_have_a_shelf_limit_and_contribute_only_their_own_bands(self):
        x=libtests.sine(40,24000,.01)
        volume=lambda y:20*math.log10(libtests.rms(y[11025:])/libtests.rms(x[11025:]))
        for effect,count in ((120,1),(121,2)):
            self.assertEqual(self.c.lib_parameter_count(effect),1+3*count)
            with_shelves={0:count,**{3+3*i:6 for i in range(count)}}
            self.assertAlmostEqual(volume(self.render(effect,x,with_shelves)),6*count,delta=.15)
        self.assertAlmostEqual(volume(self.render(121,x,{0:1,3:6,6:6})),6,delta=.15)
    def test_dedicated_shelves_have_independent_gain_and_slope(self):
        for frequency,gain in ((40,12),(18000,-12)):
            x=libtests.sine(frequency,48000,.005)
            y=self.render(122,x,{2:12,5:-12})
            self.assertAlmostEqual(20*math.log10(libtests.rms(y[24000:])/libtests.rms(x[24000:])),gain,delta=.15)
        x=libtests.sine(1000,48000,.005)
        shallow=self.render(122,x,{1:.1,2:12})
        steep=self.render(122,x,{1:1,2:12})
        self.assertGreater(libtests.rms(shallow[24000:]), 1.15*libtests.rms(steep[24000:]))
    def test_zero_slope_bypasses_only_that_shelf(self):
        x=libtests.pluck(4096,a=.003)
        p={1:0.,2:12.,4:0.,5:-12.}
        dry=self.render(122,x,{})
        self.assertEqual(self.render(122,x,p),dry)
        for slope,other_gain in ((1,5),(4,2)):
            active={**p,slope:1.}
            self.assertNotEqual(self.render(122,x,active),dry)
            self.assertEqual(self.render(122,x,active),self.render(122,x,{**active,other_gain:0.}))
    def test_partition_identity_and_ten_control_catalog(self):
        x=libtests.pluck(12000,a=.003);params={0:{0:2,1:0,2:300,3:6,4:300,5:1500,6:-9,7:1,8:6000,9:3}}
        self.chain([PEQ],params=params);a=self.run_(x,chunk=17)
        self.chain([PEQ],params=params);b=self.run_(x,chunk=64,reference=True);self.assertEqual(a,b)
        d=json.loads((Path(__file__).resolve().parents[1]/'web/effects-48k.json').read_text());e=d['effects'][str(PEQ)]
        self.assertEqual(e['short'],'PEQ-3');self.assertEqual(e['name'],'3-BAND PARAMETRIC EQ')
        self.assertEqual(sum(group.count(PEQ) for group in d['picker']),1)
        self.assertEqual(len(e['params']),10)
        self.assertEqual([p['initial'] for p in e['params']],DEFAULTS)
        self.assertEqual([p['name'] for p in e['params']],['SHELVES']+[f'B{b} {name}' for b in (1,2,3) for name in ('Q/SHAPE','FREQ','GAIN')])
        self.assertEqual(e['params'][0]['labels'],['0','1','2','3'])
        self.assertEqual(self.c.lib_parameter_count(PEQ),10)
        eq_category=d['categories'].index('EQ')
        self.assertEqual(self.c.lib_category(PEQ),eq_category)
        self.assertIn(PEQ,d['picker'][eq_category])
if __name__=='__main__':unittest.main()
