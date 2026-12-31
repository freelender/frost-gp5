"""PLATE (123): the synthesis.guru plate reverb on the delay ring, through the real registry and its block entry
(tests/new_effects_host.c). Host evidence only: its DSP cost in engine/load_costs.h is an estimate until it is
measured on the pedal. ANT DELAY beside it (the ring's tail untouched) is checked in test_antdly.py."""
import ctypes as ct,json,math,random,unittest
from new_effect_probe import FS,ROOT,Probe,rms
DECAY,TONE,MOD,MIX,PREDELAY,TAIL=range(6)
CLEAR=1024                     # the window is cleared over the first 1,024 samples (dry only meanwhile)
def pluck(n,seed=1):
    """Plucked notes: decaying noise bursts every 0.5 s, then nothing."""
    r=random.Random(seed);out=[0.]*n
    for start in range(0,n-FS//4+1,FS//2):
        z=0.
        for i in range(FS//4):z+=.5*(r.uniform(-1,1)-z);out[start+i]+=.4*z*math.exp(-i/(.05*FS))
    return out
class PlateTests(Probe,unittest.TestCase):
    TYPE=123;NAME='plate'
    def test_registry(self):
        c=self.c;names=['DECAY','TONE','MOD','MIX','PREDELAY','TAIL']
        self.assertEqual(c.lib_name(self.TYPE),b'PLATE')
        self.assertEqual([c.lib_parameter_name(self.TYPE,p).decode() for p in range(c.lib_parameter_count(self.TYPE))],names)
        cat=json.loads((ROOT/'web/effects-48k.json').read_text());e=cat['effects'][str(self.TYPE)]
        self.assertEqual(e['short'],'PLATE');self.assertEqual([p['name'] for p in e['params']],names)
        self.assertEqual(cat['categories'][e['category']],'REVERB');self.assertEqual(cat['picker'][e['category']][0],self.TYPE)   # first reverb
        self.assertEqual(e['ringRoom'],[18432,18432,7]);self.assertTrue(e['leavesTail'])
        l,r=self.stereo(pluck(FS));self.assertNotEqual(l,r)                                                                 # a stereo effect
        c.lib_bound.restype=ct.c_float
        self.assertEqual([c.lib_bound(self.TYPE,p,2) for p in range(6)],[60.,55.,25.,30.,0.,0.])
        self.assertEqual(c.lib_workspace(self.TYPE),c.lib_workspace(42))   # the delay ring, like TAPE
    def test_dry_while_the_window_clears_then_reverb(self):
        x=pluck(FS)
        y=self.render(x,{MIX:100.})
        self.assertEqual(max(abs(v) for v in y[:CLEAR]),0.)                 # MIX 100: no dry, and no wet yet
        self.assertGreater(rms(y[FS//2:]),.01)
        y=self.render(x,{MIX:0.})
        self.assertLess(max(abs(u-v) for u,v in zip(x,y)),1e-6)            # MIX 0: the dry, untouched
    def test_block_equals_sample_bit_for_bit(self):
        x=pluck(FS)
        for p in ({},{DECAY:100.,MOD:100.,PREDELAY:137.},{TONE:0.,MIX:80.}):
            with self.subTest(p=p):
                l64,r64=self.stereo(x,p,64);l1,r1=self.stereo(x,p,1);l7,r7=self.stereo(x,p,7)
                self.assertEqual(l64,l1);self.assertEqual(r64,r1);self.assertEqual(l64,l7);self.assertEqual(r64,r7)
    def test_stereo_mid_is_the_mono_output(self):
        x=pluck(FS)
        m=self.render(x,{MIX:60.});l,r=self.stereo(x,{MIX:60.})
        self.assertNotEqual(l,r)
        self.assertLess(max(abs((a+b)*.5-c) for a,b,c in zip(l,r,m)),1e-6)
    def test_silence_in_silence_out(self):
        self.assertEqual(max(abs(v) for v in self.render([0.]*FS,{MIX:100.,DECAY:100.})),0.)
    def test_decay_sets_the_tail_length(self):
        x=[0.]*CLEAR+pluck(FS//2)+[0.]*(3*FS)
        short=self.render(x,{DECAY:0.,MIX:100.});long=self.render(x,{DECAY:100.,MIX:100.})
        seg=slice(CLEAR+int(1.5*FS),CLEAR+2*FS)
        self.assertGreater(rms(long[seg]),30*rms(short[seg]))
    def test_predelay_holds_the_wet_back(self):
        x=[0.]*(2*CLEAR)+[.5]+[0.]*FS                                     # one click after the clear
        def onset(y):return next(i for i,v in enumerate(y) if abs(v)>1e-4)
        a=self.render(x,{MIX:100.,PREDELAY:0.});b=self.render(x,{MIX:100.,PREDELAY:200.})
        # the pre-delay glides to the knob from 0 (50 ms), so allow for the glide: well over 150 ms later
        self.assertGreater(onset(b)-onset(a),int(.150*FS))
        self.assertLess(onset(b)-onset(a),int(.205*FS))
    def test_extremes_stay_bounded(self):
        """Loud square pulses at DECAY 100 (the original's longest, a near-endless wash) and MOD 100: finite and bounded."""
        x=[.9 if (i//60)%2 else -.9 for i in range(20000)]+[0.]*int(10*FS)
        for p in ({DECAY:100.,TONE:100.,MOD:100.,MIX:100.},{DECAY:100.,TONE:0.,MOD:0.,MIX:100.,PREDELAY:200.}):
            with self.subTest(p=p):self.assertLess(max(abs(v) for v in self.render(x,p)),8.0)
    def test_loud_sustained_notes_do_not_overflow_the_tank(self):
        """A boosted note held at DECAY 100 (238.9 Hz rings the tank most): the half floats' range is railed, so no
        infinity or NaN goes round, every sample stays inside the chain's +/-16 and the reverb then fades."""
        x=[0.]*CLEAR+[2.*math.sin(2*math.pi*238.9*i/FS) for i in range(4*FS)]+[0.]*(4*FS)
        for amp in (1.,2.):
            with self.subTest(amp=amp):
                y=self.render([amp*v for v in x],{DECAY:100.,MOD:0.,MIX:100.})
                self.assertTrue(all(abs(v)<16. for v in y))             # false for NaN too
                self.assertLess(rms(y[-FS//2:]),.75*rms(y[4*FS:4*FS+FS//2]))
    def test_tail_ends_in_exact_silence(self):
        """At the default DECAY the tail reaches exact zero: half floats round a fading tail down to +0 and the filter
        states are flushed, so silence stays silence (no denormals, no endless hiss)."""
        x=[0.]*CLEAR+pluck(FS//2)+[0.]*int(40*FS)
        y=self.render(x,{MIX:100.})
        self.assertEqual(max(abs(v) for v in y[-FS:]),0.)
if __name__=='__main__':unittest.main()
