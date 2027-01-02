"""Stage 2c tuner pitch detector (effects/tuner) on synthetic material at
48.0 kHz in 64-sample blocks: sines and Karplus-Strong plucked strings with
harmonics and decay, guitar E2..E4 and bass B0, detuned by known cents. Host
check of the algorithm only (no pedal timing)."""
import ctypes as ct,math,os,random,sys,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
from host import build
NOTES={'B0':30.868,'E1':41.203,'E2':82.407,'A2':110.0,'D3':146.832,'G3':195.998,'B3':246.942,'E4':329.628,'E5':659.255}
def pluck(f,seconds=1.5,fs=48000,seed=1,amp=0.5):
    """Karplus-Strong with a first-order allpass for the fractional delay, so the pitch is exact."""
    r=random.Random(seed);L=fs/f-0.5;n=int(L);frac=L-n
    line=[r.uniform(-1,1)*amp for _ in range(n)];a=(1-frac)/(1+frac);ap_x=ap_y=0.0;prev=0.0;out=[];i=0
    for _ in range(int(seconds*fs)):
        x=line[i];y=0.997*0.5*(x+prev);prev=x
        z=a*y+ap_x-a*ap_y;ap_x=y;ap_y=z
        line[i]=z;out.append(x);i=(i+1)%n
    return out
class TunerTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        c=cls.c=ct.CDLL(str(build(ROOT/('build/tuner_host.dll' if os.name=='nt' else 'build/tuner_host.so'),ROOT/'tests/tuner_host.c')))
        c.tu_freq.restype=ct.c_float;c.tu_clarity.restype=ct.c_float
    def run_(self,x):
        c=self.c;c.tu_start();est=[];last=0
        for i in range(0,len(x)-63,64):
            a=(ct.c_float*64)(*x[i:i+64]);c.tu_block(a,64)
            if c.tu_seq()!=last:last=c.tu_seq();est.append(c.tu_freq())
        return est
    def cents(self,f,ref):return 1200*math.log2(f/ref)
    def test_sines_are_within_half_a_cent(self):
        for name,f in NOTES.items():
            for detune in (-23.0,0.0,17.0):
                ft=f*2**(detune/1200);x=[0.3*math.sin(2*math.pi*ft*i/48000) for i in range(48000)]
                est=[e for e in self.run_(x) if e][2:]
                self.assertGreater(len(est),5,name)
                worst=max(abs(self.cents(e,ft)) for e in est);self.assertLess(worst,1.0 if f>500 else 0.5,(name,detune,worst))   # E5 (12th fret): <1 cent
    def test_plucked_strings_read_the_right_note(self):
        for name,f in NOTES.items():
            if name=='E5':continue
            x=pluck(f,seed=sum(map(ord,name)));est=[e for e in self.run_(x) if e][6:27]   # the first ones (0.2 s), on the pick attack, can be an octave low
            self.assertGreater(len(est),4,name)
            ref=sorted(est)[len(est)//2]
            self.assertLess(abs(self.cents(ref,f)),50.0,(name,ref))                    # the right note: no octave errors
            self.assertLess(max(abs(self.cents(e,ref)) for e in est),1.0,(name,est))  # steady within 1 cent
    def test_a_turn_of_the_peg_is_followed_within_a_tenth_of_a_second(self):
        for name in ('E2','A2','D3','G3','B3','E4'):
            f=NOTES[name];phase=0.0;x=[]
            for i in range(48000):
                phase+=2*math.pi*(f*2**(-20/1200) if i<24000 else f)/48000;x.append(0.3*math.sin(phase))
            c=self.c;c.tu_start();last=0;late=0.0
            for i in range(0,len(x)-63,64):
                c.tu_block((ct.c_float*64)(*x[i:i+64]),64)
                if i>=24000 and (c.tu_seq()==last or abs(self.cents(c.tu_freq(),f))>2) and not late:continue
                if i>=24000 and not late:late=(i-24000)/48
                last=c.tu_seq()
            self.assertGreater(late,0,name);self.assertLess(late,100,(name,late))
    def test_readings_come_about_thirty_times_a_second_and_silence_reads_nothing(self):
        x=[0.3*math.sin(2*math.pi*110*i/48000) for i in range(48000)];est=self.run_(x)
        self.assertGreaterEqual(len(est),28)
        self.assertTrue(all(e==0 for e in self.run_([0.0]*24000)))
        self.assertLessEqual(self.c.tu_bytes(),70000)                  # fits the borrowed delay line
    def ring(self,f,start,fall,hum=-85.0,noise=-85.0,seconds=3.2):
        """(time, reading) of a string that starts at `start` dBFS RMS and falls `fall` dB a second, over mains hum and noise."""
        r=random.Random(7);c=self.c;c.tu_start();last=0;out=[];w=2*math.pi/48000
        h=10**(hum/20)*1.35;z=10**(noise/20)
        for b in range(int(seconds*750)):
            a=10**((start-fall*b/750)/20)*1.15 if f else 0.0;x=[]
            for i in range(b*64,b*64+64):
                s=a*(math.sin(w*f*i)+0.6*math.sin(2*w*f*i)+0.3*math.sin(3*w*f*i))
                x.append(s+h*(0.6*math.sin(50*w*i)+0.7*math.sin(150*w*i)+0.5*math.sin(250*w*i))+z*r.gauss(0,1))
            c.tu_block((ct.c_float*64)(*x),64)
            if c.tu_seq()!=last:last=c.tu_seq();out.append((b/750,c.tu_freq()))
        return out
    def test_a_quiet_string_is_read_while_it_rings_out(self):
        for name in ('E2','A2','D3','G3','B3','E4'):                   # like a passive pickup: below -60 dBFS after 0.5 s, -75 after 3 s
            got=[e for t,e in self.ring(NOTES[name],-57.0,6.0) if 0.2<t<3.0];heard=[e for e in got if e]
            self.assertGreater(len(heard),0.9*len(got),name)
            self.assertLess(max(abs(self.cents(e,NOTES[name])) for e in heard),50.0,name)
    def test_hum_and_noise_of_an_idle_pickup_read_nothing(self):
        for hum,noise in ((-85.0,-85.0),(-72.0,-80.0),(-63.0,-75.0)):
            self.assertEqual([e for t,e in self.ring(0,0.0,0.0,hum,noise,2.0) if e],[],hum)
    def mix(self,parts,seconds):
        """(time, reading) of tones over faint noise; a part is (Hz, dBFS RMS at its start, dB a second it falls, start, harmonics)."""
        r=random.Random(7);c=self.c;c.tu_start();last=0;out=[]
        for b in range(int(seconds*750)):
            x=[1e-9**0.5*r.gauss(0,1) for _ in range(64)]
            for f,db,fall,start,tones in parts:
                t=b/750-start
                if t<0:continue
                a=10**((db-fall*t)/20)*math.sqrt(2/sum(h*h for h in tones));w=2*math.pi*f/48000
                for i in range(64):x[i]+=a*sum(h*math.sin((n+1)*w*(b*64+i)) for n,h in enumerate(tones))
            c.tu_block((ct.c_float*64)(*x),64)
            if c.tu_seq()!=last:last=c.tu_seq();out.append((b/750,c.tu_freq()))
        return out
    STRING=(1.0,0.6,0.3)
    def test_harmonics_of_quiet_mains_hum_are_no_note(self):
        for f in (50,60,100,120,150,180,240,250):
            for db in (-63.0,-68.0):
                self.assertEqual([e for t,e in self.mix([(f,db,0.0,0.0,(1.0,))],0.6) if e],[],(f,db))
    def test_a_faded_string_does_not_stay_on_a_hum_harmonic(self):
        for f,hum in ((146.832,150),(123.471,120),(97.999,100),(184.997,180)):
            got=self.mix([(f,-50.0,24.0,0.0,self.STRING),(hum,-80.0,0.0,0.0,(1.0,))],2.6)
            self.assertTrue(all(e for t,e in got if 0.2<t<0.8),f)
            self.assertEqual([e for t,e in got if t>2.0 and e],[],(f,hum))
    def test_a_string_fading_into_hum_does_not_turn_into_a_lower_note(self):
        for f in (82.407,110.0,146.832):
            for hum in (50,60):
                heard=[e for t,e in self.mix([(f,-50.0,12.0,0.0,self.STRING),(hum,-75.0,0.0,0.0,(1.0,))],2.6) if e]
                self.assertGreater(len(heard),30,(f,hum));self.assertLess(max(abs(self.cents(e,f)) for e in heard),50.0,(f,hum))
    def test_a_quiet_lower_string_is_read_when_plucked(self):
        got=self.mix([(110.0,-57.0,20.0,0.0,self.STRING),(82.407,-63.0,6.0,1.0,self.STRING)],1.6)
        heard=[e for t,e in got if t>1.2];self.assertTrue(all(heard))
        self.assertLess(max(abs(self.cents(e,82.407)) for e in heard),50.0)
if __name__=='__main__':unittest.main()
