"""effects/shimmer (SHIMMER): octave-up echoes smeared into a pad, on the delay ring at half
rate like TAPE, through the real registry and the settled block entry. Host evidence only;
its pedal DSP cost in engine/load_budget.h is TAPE's until measured on the pedal
(tools/shimmer_arm_bench.py compares the two in the ARM emulator)."""
import ctypes as ct,cmath,math,os,struct,sys,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
from host import build
SHIMMER=68;TAPE=42
FS=44100
def tone(x,f):
    s=sum(v*cmath.exp(-2j*math.pi*f*i/FS) for i,v in enumerate(x));return 2*abs(s)/len(x)
def rms(x):return math.sqrt(sum(v*v for v in x)/max(1,len(x)))
class ShimmerTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        c=cls.c=ct.CDLL(str(build(ROOT/('build/shimmer_tests.dll' if os.name=='nt' else 'build/shimmer_tests.so'),ROOT/'tests/new_effects_host.c')))
        c.ne_set.argtypes=[ct.c_uint,ct.c_float]
        for f in (c.ne_render,c.ne_render_shimmer_block):f.argtypes=[ct.POINTER(ct.c_float),ct.POINTER(ct.c_float),ct.c_uint]
        c.lib_name.restype=ct.c_char_p;c.lib_bound.restype=ct.c_float;c.lib_parameter_name.restype=ct.c_char_p
    def render(self,x,params=None,block=True):
        c=self.c;c.ne_reset(SHIMMER)
        for i,v in (params or {}).items():self.assertEqual(c.ne_set(i,v),1,(i,v))
        a=(ct.c_float*len(x))(*x);b=(ct.c_float*len(x))()
        (c.ne_render_shimmer_block if block else c.ne_render)(a,b,len(x))
        y=list(b);self.assertTrue(all(math.isfinite(v) and abs(v)<=8.0 for v in y));return y
    def test_registry(self):
        c=self.c;self.assertEqual(c.lib_name(SHIMMER),b'SHIMMER');self.assertEqual(c.lib_parameter_count(SHIMMER),7)
        self.assertEqual([c.lib_parameter_name(SHIMMER,p) for p in range(7)],[b'TIME',b'REPEAT',b'MIX',b'SHIMMER',b'TONE',b'SMEAR',b'TAIL'])
        self.assertEqual([c.lib_bound(SHIMMER,p,2) for p in range(7)],[380.,60.,35.,70.,50.,60.,0.])
        self.assertEqual((c.lib_bound(SHIMMER,0,0),c.lib_bound(SHIMMER,0,1)),(60.,750.))
        self.assertEqual(c.lib_workspace(SHIMMER),c.lib_workspace(TAPE))      # the delay ring, one delay per chain
        self.assertEqual(c.lib_category(SHIMMER),c.lib_category(TAPE))        # DELAY
    def test_first_echo_arrives_at_time(self):
        x=[0.]*30000;x[100]=1.
        y=self.render(x,{0:200.,2:100.,3:0.,5:0.})
        peak=max(range(len(y)),key=lambda i:abs(y[i]))
        self.assertLess(abs(peak-(100+200*44.1)),40,peak)                     # 8,820 samples, plus filters
    def test_repeats_go_up_an_octave(self):
        """A 330 Hz burst, TIME 300 ms: with SHIMMER 100 the first repeat is 660 Hz and the second
        1320 Hz (each pass through the loop goes up again); with SHIMMER 0 both stay at 330 Hz."""
        n=int(.15*FS);burst=[.3*math.sin(2*math.pi*330*i/FS) for i in range(n)]
        x=burst+[0.]*int(1.0*FS)
        def repeats(sh):
            y=self.render(x,{0:300.,1:70.,2:100.,3:sh,4:100.,5:0.})
            one,two=y[int(.33*FS):int(.33*FS)+4096],y[int(.63*FS):int(.63*FS)+4096]
            return [tone(one,f) for f in (330,660,1320)],[tone(two,f) for f in (330,660,1320)],rms(one)
        (a0,b0,r0)=repeats(0.);(a1,b1,r1)=repeats(100.)
        self.assertGreater(a0[0],4*max(a0[1:]));self.assertGreater(b0[0],4*max(b0[1:]))
        self.assertGreater(a1[1],3*max(a1[0],a1[2]));self.assertGreater(b1[2],3*max(b1[0],b1[1]))
        self.assertGreater(r1,.5*r0)      # the octave keeps most of the level (about -3 dB; the grains spread it around 660 Hz)
    def test_block_entry_matches_the_sample_entry(self):
        x=[.4*math.sin(2*math.pi*196*i/FS)*(1 if (i//9000)%2==0 else 0) for i in range(40000)]
        p={0:120.,1:80.,3:60.,5:70.}
        a,b=self.render(x,p,True),self.render(x,p,False)   # same arithmetic; the host compiler may fuse differently
        self.assertLess(max(abs(u-v) for u,v in zip(a,b)),1e-5)
    def test_feedback_stays_bounded_and_dies_away(self):
        x=[.9 if (i//60)%2 else -.9 for i in range(20000)]+[0.]*int(12*FS)
        for fb in (60.,100.):
            y=self.render(x,{0:60.,1:fb,2:100.,3:100.,4:100.,5:100.})
            self.assertLess(max(abs(v) for v in y),4.0)
            if fb<100.:self.assertLess(rms(y[-FS:]),1e-3)
    def test_dry_at_mix_zero(self):
        x=[.2*math.sin(2*math.pi*440*i/FS) for i in range(8192)]
        f32=[struct.unpack('f',struct.pack('f',v))[0] for v in x]
        self.assertEqual(self.render(x,{2:0.}),f32)
if __name__=='__main__':unittest.main()
