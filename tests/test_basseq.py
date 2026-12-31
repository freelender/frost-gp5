"""BASSEQ (116): the seven-band bass graphic EQ (the Boss GEB-7's bands), through the real registry and its
block entry (tests/new_effects_host.c). Host evidence only; the DSP cost in load_budget.h is an estimate until
the ARM emulator and the pedal measure it."""
import ctypes as ct,math,os,unittest
from new_effect_probe import FS,ROOT,Probe,rms,sine,tone
from host import build   # tools/, on the path since new_effect_probe
LEVEL,B50,B120,B400,B500,B800,B4K5,B10K=range(8)
CENTRES=[50.,120.,400.,500.,800.,4500.,10000.]
def noise(n,a=.3,seed=1):
    out=[];s=seed
    for _ in range(n):s=(s*1103515245+12345)&0x7fffffff;out.append(a*(s/0x3fffffff-1.))
    return out
class BassEqTests(Probe,unittest.TestCase):
    TYPE=116;NAME='basseq'
    SETS=[{},{B50:15.,B120:-15.,B400:6.,B500:-6.,B800:12.,B4K5:-12.,B10K:15.,LEVEL:-15.},{B50:-15.,B800:-15.,LEVEL:15.}]
    def db(self,f,params,a=.1):
        n=FS*2 if f<200 else FS//2
        y=self.render(sine(f,n,a),params)[n//2:]
        return 20*math.log10(tone(y,f)/a)
    def test_registry(self):
        self.check_registry(b'BASSEQ',['LEVEL','50','120','400','500','800','4.5K','10K'],'EQ',workspace=False)
        self.assertEqual(self.c.lib_parameter_count(self.TYPE),8)
        self.c.lib_bound.restype=ct.c_float
        for p in range(8):self.assertEqual([self.c.lib_bound(self.TYPE,p,i) for i in range(3)],[-15.,15.,0.],p)
    def test_block_equals_sample(self):
        for params in self.SETS:self.check_parity(params)
    def test_flat_is_transparent(self):
        for f in (41.2,100.,1000.,6000.):self.assertAlmostEqual(self.db(f,{}),0.,delta=.01,msg=f)
    def test_each_band_gives_its_setting_at_its_centre(self):
        """A Regalia-Mitra section gives exactly its dB at its centre; the other bands at 0 dB are transparent."""
        for band,f in enumerate(CENTRES,B50):
            for g in (15.,-15.,6.):
                self.assertAlmostEqual(self.db(f,{band:g}),g,delta=.3,msg=(band,f,g))
    def test_bands_stay_in_their_place(self):
        """A full 50 Hz boost is under 0.3 dB at 800 Hz, a full 10 kHz boost about 1 dB at 1 kHz (EQ-9's sections
        widen as they boost); the narrower 400 Hz band is down by more than half its boost at 800 Hz."""
        self.assertAlmostEqual(self.db(800.,{B50:15.}),0.,delta=.3)
        self.assertLess(self.db(1000.,{B10K:15.}),1.2)
        self.assertLess(self.db(800.,{B400:12.}),5.)
        self.assertGreater(self.db(800.,{B400:12.}),.5)
    def test_sounds_as_the_block_up_to_0_5_1(self):
        """effects/parametric_eq plays it now; presets saved with the earlier code (effects/basseq) must not change."""
        old=ct.CDLL(str(build(ROOT/('build/basseq_before.dll' if os.name=='nt' else 'build/basseq_before.so'),ROOT/'tests/basseq_before_host.c')))
        x=noise(FS//2,.1)
        for params in self.SETS:
            p=(ct.c_float*8)(*[params.get(i,0.) for i in (B50,B120,B400,B500,B800,B4K5,B10K,LEVEL)])   # LEVEL was last
            a=(ct.c_float*len(x))(*x);b=(ct.c_float*len(x))()
            old.basseq_before(a,b,len(x),p);y=self.render(x,params)
            half=len(x)//2   # settled
            error=rms([u-v for u,v in zip(y[half:],b[half:])]);self.assertLess(error,1e-3*rms(b[half:]),params)
    def test_level(self):
        self.assertAlmostEqual(self.db(1000.,{LEVEL:-6.}),-6.,delta=.05)
        self.assertAlmostEqual(self.db(1000.,{LEVEL:15.}),15.,delta=.05)
    def test_silence_stays_silence(self):
        self.assertEqual(self.render([0.]*FS,{B50:15.,B10K:15.}),[0.]*FS)
    def test_hot_input_stays_bounded(self):
        y=self.render(noise(FS,a=4.),{B50:15.,B120:15.,LEVEL:15.})
        self.assertTrue(all(math.isfinite(v) and abs(v)<=12. for v in y))
if __name__=='__main__':unittest.main()
