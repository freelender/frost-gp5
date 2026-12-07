"""Numerical curve/tail and FIR-contract regressions; no physical sound claims."""
import ctypes as ct
import math
import os
from pathlib import Path
import sys
import unittest
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
from host import build

def f32(v):return ct.c_float(v).value
def curve(x):
    return -math.expm1(1024*math.log1p(-x/1024)) if x<=1023 else 1.0
def area(x):
    # Stable independent antiderivative for small positive arguments.
    return sum((-1)**k*x**k/k for k in range(2,20)) if x<.1 else x-math.log1p(x)
def convolve(x,h):
    return [sum(h[k]*x[i-k] for k in range(min(i+1,len(h)))) for i in range(len(x))]

class DspPrecisionTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.c=ct.CDLL(str(build(ROOT/('build/dsp_precision'+('.dll' if os.name=='nt' else '.so')),ROOT/'tests/dsp_precision_host.c')))
        cls.c.dp_sat.argtypes=[ct.c_float];cls.c.dp_sat.restype=ct.c_float
        cls.c.dp_germanium.argtypes=[ct.c_float,ct.c_float];cls.c.dp_germanium.restype=ct.c_float
        cls.c.dp_biased_pair.argtypes=[ct.POINTER(ct.c_float),ct.c_float]
        cls.c.dp_fcm.argtypes=[ct.POINTER(ct.c_float)]*3+[ct.c_uint]*2
        cls.c.dp_fcm_lite.argtypes=[ct.POINTER(ct.c_float)]*2+[ct.c_uint]*2
    def test_fcm_weak_signal_preserves_curve_slope_and_odd_symmetry(self):
        for exponent in range(2,13):
            x=f32(10**-exponent);ref=curve(x);y=self.c.dp_sat(x)
            self.assertGreater(y,0);self.assertLess(abs(y-ref)/ref,3e-7)
            self.assertEqual(self.c.dp_sat(-x),-y)
        self.assertEqual(self.c.dp_sat(0),0)
        # Cover the polynomial's full interval, not only logarithmic points.
        for k in range(1,1001):
            x=f32(.125*k/1000);self.assertLess(abs(self.c.dp_sat(x)-curve(x)),3e-8)
    def test_biased_triodes_preserve_tiny_derivative_and_original_rails(self):
        def clip(x):return math.copysign(1,x) if abs(x)>=3 else x*(27+x*x)/(27+9*x*x)
        for b in (0.,.06,.10,.20):
            bias=f32(b);K=27+9*bias*bias
            derivative=(729-162*bias*bias+9*bias**4)/(K*K)
            for magnitude in (1e-12,1e-10,1e-8):
                x=(ct.c_float*2)(magnitude,-magnitude);self.c.dp_biased_pair(x,bias)
                self.assertLess(abs(x[0]/magnitude-derivative),2e-6)
                self.assertLess(abs(x[1]/(-magnitude)-derivative),2e-6)
            for v in (-12.,-3.1,-1.,0.,1.,3.1,12.):
                x=(ct.c_float*2)(v,-v);self.c.dp_biased_pair(x,bias)
                for a,y in zip((v,-v),x):self.assertLess(abs(y-(clip(a+bias)-clip(bias))),4e-7)
    def test_germanium_adaa_does_not_quantize_quiet_segments_to_zero(self):
        for exponent in range(2,13):
            x=f32(10**-exponent);p=f32(.9*x);ref=(area(x)-area(p))/(x-p)
            y=self.c.dp_germanium(x,p);self.assertGreater(y,0)
            self.assertLess(abs(y-ref)/ref,3e-6)
            self.assertEqual(self.c.dp_germanium(-x,-p),-y)
            self.assertEqual(self.c.dp_germanium(x,-x),0)
    def test_asymmetric_fcm_aa_matches_direct_two_stage_convolution(self):
        h=list(map(f32,[(i+1)/210 for i in range(20)]))
        x=list(map(f32,[.18*math.sin(i*.17)+.03*math.cos(i*.43) for i in range(391)]))
        ref=x
        for ap,an,kp,kn in ((.8,.6,3.,2.1),(.7,.9,1.2,1.3)):
            ap,an,kp,kn=map(f32,(ap,an,kp,kn));up=[v for a in ref for v in (2*a,0.)]
            filtered=convolve(up,h)
            clipped=[ap*curve(kp*a) if a>0 else -an*curve(-kn*a) for a in filtered]
            ref=convolve(clipped,h)[::2]
        outputs=[]
        for chunk in (1,37,64):
            out=(ct.c_float*len(x))();self.c.dp_fcm((ct.c_float*20)(*h),(ct.c_float*len(x))(*x),out,len(x),chunk)
            outputs.append(list(out));self.assertLess(max(abs(a-b) for a,b in zip(out,ref)),3e-5)
        self.assertEqual(outputs[0],outputs[1]);self.assertEqual(outputs[1],outputs[2])

    STAGES=((.8,.6,3.,2.1),(.7,.9,1.2,1.3))
    def lite_ref(self,x,adaa=True):
        """Independent double-precision QUALITY LITE: per stage the mean of the curve
        between consecutive inputs, (F(a1)-F(a0))/(a1-a0), from its antiderivative;
        steps up to 1e-3 use the mean of the curve at both ends. adaa=False: plain 1x curve."""
        em1=math.expm1
        y=x
        for ap,an,kp,kn in self.STAGES:
            ap,an,kp,kn=map(f32,(ap,an,kp,kn))
            sat=lambda a:-ap*em1(-kp*a) if a>0 else an*em1(kn*a)
            F=lambda a:ap/kp*(em1(-kp*a)+kp*a) if a>0 else an/kn*(em1(kn*a)-kn*a)
            out=[];a0=0.0
            for a1 in y:
                d=a1-a0;out.append(((F(a1)-F(a0))/d if abs(d)>1e-3 else .5*(sat(a0)+sat(a1))) if adaa else sat(a1));a0=a1
            y=out
        return y
    def run_lite(self,x,chunk):
        out=(ct.c_float*len(x))();self.c.dp_fcm_lite((ct.c_float*len(x))(*x),out,len(x),chunk);return list(out)
    def test_fcm_lite_matches_antiderivative_reference_and_keeps_quiet_signals(self):
        for amp,tol in ((.6,2e-4),(.05,2e-5),(1e-4,1e-8)):
            x=list(map(f32,[amp*(math.sin(i*.37)+.3*math.cos(i*1.9)) for i in range(400)]))
            ref=self.lite_ref(x);outs=[self.run_lite(x,c) for c in (1,37,64)]
            self.assertEqual(outs[0],outs[1]);self.assertEqual(outs[1],outs[2])
            self.assertLess(max(abs(a-b) for a,b in zip(outs[0],ref)),tol,amp)
            self.assertGreater(max(abs(v) for v in outs[0]),.5*max(abs(v) for v in ref),amp)
    def test_fcm_lite_aliases_less_than_the_plain_curve(self):
        """A loud 4.0 kHz-like coherent tone: non-harmonic energy (aliasing) relative to the
        fundamental is well below the old 1x LITE curve."""
        N,b=512,47
        x=list(map(f32,[.6*math.sin(2*math.pi*b*i/N) for i in range(3*N)]))
        def resid(y):
            y=y[-N:];P=[abs(sum(y[i]*complex(math.cos(2*math.pi*k*i/N),-math.sin(2*math.pi*k*i/N)) for i in range(N)))**2 for k in range(N//2)]
            harm={h*b for h in range(1,N//2//b+1)};return 10*math.log10(sum(P[k] for k in range(1,N//2) if k not in harm)/P[b])
        new,old=resid(self.run_lite(x,64)),resid(self.lite_ref(x,adaa=False))
        self.assertLess(new,old-6,(new,old))

if __name__=='__main__':unittest.main()
