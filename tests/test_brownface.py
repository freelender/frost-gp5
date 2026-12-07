"""effects/brownface (BRTREM): a Brownface-style harmonic tremolo, through the real registry and the
settled block entry. Host evidence only; its pedal DSP cost in engine/load_budget.h is an emulator
estimate (tools/brownface_arm_bench.py) until measured on the pedal. H-TREM (ID 55) is untouched."""
import ctypes as ct,cmath,math,os,struct,sys,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
from host import build
BRTREM=69;HTREM=55
FS=44100
RATE,DEPTH,FREQ,SHAPE,MODE=range(5)
def sine(f,n,a=.2):return [a*math.sin(2*math.pi*f*i/FS) for i in range(n)]
def rms(x):return math.sqrt(sum(v*v for v in x)/max(1,len(x)))
class BrownfaceTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        c=cls.c=ct.CDLL(str(build(ROOT/('build/brownface_tests.dll' if os.name=='nt' else 'build/brownface_tests.so'),ROOT/'tests/new_effects_host.c')))
        c.ne_set.argtypes=[ct.c_uint,ct.c_float]
        for f in (c.ne_render,c.ne_render_brownface_block):f.argtypes=[ct.POINTER(ct.c_float),ct.POINTER(ct.c_float),ct.c_uint]
        c.lib_name.restype=ct.c_char_p;c.lib_bound.restype=ct.c_float;c.lib_parameter_name.restype=ct.c_char_p
    def render(self,x,params=None,block=True):
        c=self.c;c.ne_expression(0);c.ne_reset(BRTREM)
        for i,v in (params or {}).items():self.assertEqual(c.ne_set(i,v),1,(i,v))
        a=(ct.c_float*len(x))(*x);b=(ct.c_float*len(x))()
        (c.ne_render_brownface_block if block else c.ne_render)(a,b,len(x))
        y=list(b);self.assertTrue(all(math.isfinite(v) and abs(v)<=8.0 for v in y));return y
    def envelope(self,y,win=441):return [rms(y[i:i+win]) for i in range(0,len(y)-win,win)]
    def test_registry(self):
        c=self.c;self.assertEqual(c.lib_name(BRTREM),b'BRTREM');self.assertEqual(c.lib_parameter_count(BRTREM),5)
        self.assertEqual([c.lib_parameter_name(BRTREM,p) for p in range(5)],[b'RATE',b'DEPTH',b'FREQ',b'SHAPE',b'MODE'])
        self.assertEqual([c.lib_bound(BRTREM,p,2) for p in range(5)],[4.,60.,700.,50.,0.])
        self.assertAlmostEqual(c.lib_bound(BRTREM,0,0),.2,places=6);self.assertEqual(c.lib_bound(BRTREM,0,1),12.)   # RATE 0.2..12 Hz
        self.assertEqual((c.lib_bound(BRTREM,2,0),c.lib_bound(BRTREM,2,1)),(250.,2000.))
        self.assertEqual(c.lib_workspace(BRTREM),0);self.assertEqual(c.lib_category(BRTREM),4)   # MODULATION
        self.assertEqual(c.lib_state_bytes(),120)
        # H-TREM keeps its ID, name and parameters
        self.assertEqual(c.lib_name(HTREM),b'H-TREM');self.assertEqual(c.lib_parameter_count(HTREM),3)
        self.assertEqual([c.lib_bound(HTREM,p,2) for p in range(3)],[5.,60.,50.])
    def test_depth_zero_is_flat_away_from_the_crossover(self):
        """lp - hp = (w^2 - s^2)/D has |H|^2 = 1 + 2 r^2/(1 + r^4), r = f/fc: unity far from FREQ and +3 dB (x1.414)
        at FREQ itself (it has no notch, unlike lp + hp, but it is not a perfect all-pass either)."""
        for f in (100,200,350,700,1400,2800,5000):
            x=sine(f,16384);y=self.render(x,{DEPTH:0.})
            r=f/700.;want=math.sqrt(1+2*r*r/(1+r**4))
            self.assertAlmostEqual(rms(y[8192:])/rms(x[8192:]),want,delta=.02,msg=f)
        for f in (100,5000):
            x=sine(f,16384);y=self.render(x,{DEPTH:0.});self.assertAlmostEqual(rms(y[8192:])/rms(x[8192:]),1.0,delta=.03,msg=f)
        x=sine(700,16384);y=self.render(x,{DEPTH:0.,MODE:1.});self.assertLess(max(abs(a-b) for a,b in zip(x,y)),1e-6)   # STD: untouched
    def test_harmonic_mode_moves_lows_and_highs_in_opposite_phase(self):
        lo,hi=sine(120,FS*2),sine(4000,FS*2)
        p={RATE:2.,DEPTH:100.,FREQ:700.,SHAPE:50.}
        elo=self.envelope(self.render(lo,p));ehi=self.envelope(self.render(hi,p))
        self.assertGreater(max(elo),4*min(elo)+1e-3);self.assertGreater(max(ehi),4*min(ehi)+1e-3)    # both bands pulse
        n=len(elo);mlo=sum(elo)/n;mhi=sum(ehi)/n
        cov=sum((a-mlo)*(b-mhi) for a,b in zip(elo,ehi))/n
        self.assertLess(cov,0);self.assertLess(cov/(rms([a-mlo for a in elo])*rms([b-mhi for b in ehi])),-.9)   # opposite phase
    def test_standard_mode_is_amplitude_only(self):
        p={RATE:2.,DEPTH:100.,SHAPE:50.,MODE:1.}
        envs=[]
        for f in (100,700,4000):
            envs.append(self.envelope(self.render(sine(f,FS*2),p)))
        for e in envs[1:]:self.assertLess(max(abs(a/(b+1e-9)-1) for a,b in zip(envs[0][2:-2],e[2:-2]) if a>.2*max(envs[0])),.05)   # every frequency has the same gain curve
        self.assertGreater(max(envs[0]),5*min(envs[0])+1e-4)
        # frequency content: a sine stays a sine (the tremolo only multiplies by a slow gain)
        y=self.render(sine(1000,FS),p);self.assertLess(max(abs(v) for v in y),.2*1.22+1e-3)
    def test_shape_morphs_triangle_sine_square(self):
        def gain_curve(shape):
            x=[.2]*FS*2;y=self.render(x,{RATE:1.,DEPTH:100.,SHAPE:shape,MODE:1.})   # DC through STD: the gain itself
            return [v/(.2*1.22) for v in y[:FS]]
        tri,sin_,sq=gain_curve(0.),gain_curve(50.),gain_curve(100.)
        for g in (tri,sin_,sq):self.assertLess(abs(min(g)),.01);self.assertAlmostEqual(max(g),1.,delta=.01)
        q=FS//8                                  # an eighth of the cycle: triangle 0.25, sine-like 0.125, square 0
        mid=lambda g:g[FS//4+0]                  # a quarter in: gain 0.5 for all three
        for g in (tri,sin_,sq):self.assertAlmostEqual(mid(g),.5,delta=.03)
        self.assertAlmostEqual(tri[q],.25,delta=.03)
        self.assertAlmostEqual(sin_[q],.125,delta=.03);self.assertLess(sin_[q],tri[q]-.05)   # the parabola lingers near the extremes
        self.assertLess(sq[q],.05)                                                          # soft square: low most of the half cycle
        time_near_max=lambda g:sum(1 for v in g if v>.9)
        self.assertGreater(time_near_max(sq),time_near_max(sin_)+FS//20);self.assertGreater(time_near_max(sin_),time_near_max(tri))
    def test_block_entry_matches_the_sample_entry(self):
        x=[.4*math.sin(2*math.pi*196*i/FS)*(1 if (i//9000)%2==0 else 0)+.05*math.sin(2*math.pi*3100*i/FS) for i in range(40000)]
        for p in ({RATE:5.,DEPTH:80.,FREQ:500.,SHAPE:70.},{RATE:7.5,DEPTH:100.,FREQ:2000.,SHAPE:100.},{RATE:.3,DEPTH:60.,SHAPE:20.,MODE:1.}):
            a,b=self.render(x,p,True),self.render(x,p,False)   # same arithmetic; the host compiler may fuse differently
            self.assertLess(max(abs(u-v) for u,v in zip(a,b)),1e-5,p)
    def test_extremes_stay_finite_and_bounded(self):
        x=[.9 if (i//40)%2 else -.9 for i in range(20000)]
        for rate in (.2,12.):
            for depth in (0.,100.):
                for freq in (250.,2000.):
                    for shape in (0.,100.):
                        for mode in (0.,1.):
                            y=self.render(x,{RATE:rate,DEPTH:depth,FREQ:freq,SHAPE:shape,MODE:mode})
                            self.assertLess(max(abs(v) for v in y),3.)
        self.render([0.]*4096,{DEPTH:100.})
    def test_level_compensation(self):
        """Peak gain is 1 + 0.22 * depth: a full-depth tremolo's loudest moment is 1.22 (STD mode, DC)."""
        y=self.render([.2]*FS,{RATE:1.,DEPTH:100.,MODE:1.});self.assertAlmostEqual(max(y)/.2,1.22,delta=.01)
        y=self.render([.2]*FS,{RATE:1.,DEPTH:50.,MODE:1.});self.assertAlmostEqual(max(y)/.2,1.11,delta=.01)
if __name__=='__main__':unittest.main()
