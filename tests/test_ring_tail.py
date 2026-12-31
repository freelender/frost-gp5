"""2026-12-20: tail delays. DIGI, TAPE, BBD and PING can share the delay ring with one owner that leaves room (SHIMMER,
FREEZE, REVERSE, LOFI, DUCKVERB, PITCH DELAY, VERBITY2, CLEARCOAT): the owner keeps the ring's start, the delay runs in
the free end with its TIME capped by the room (engine/metadata.h, effects/delay/delay.h, engine/chain.h). Host chain."""
import ctypes as ct,os,sys,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'tools'),str(ROOT/'tests')]
from host import build
GAIN,DELAY,DIGI,BBD,TAPE,PING=0,5,17,18,42,60
SHIMMER,FREEZE,REVERSE,LOFI,VERBITY2,DUCKVERB,CLEARCOAT=68,70,71,72,73,74,75
DUALECHO,PITCHDLY,ANTDLY,EMPTY=80,96,109,255
REVERB,SPACE,SPRING,TAPESTOP,HAVOC,GRAIN,PAD=8,19,20,92,99,113,114
SR=48000

class RingTailTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        c=cls.c=ct.CDLL(str(build(ROOT/('build/ring_tail.dll' if os.name=='nt' else 'build/ring_tail.so'),ROOT/'tests/chain_host.c')))
        c.chain_set.argtypes=[ct.c_uint,ct.c_uint,ct.c_float];c.chain_tail_start.argtypes=[ct.c_uint,ct.c_float]
        c.chain_parameter_name.restype=ct.c_char_p;c.chain_parameter_bound.restype=ct.c_float
    def admits(self,*types):
        a=(ct.c_uint*len(types))(*types);return self.c.chain_ring_admits(a,len(types))
    def configure(self,*types):
        c=self.c;c.chain_init();a=(ct.c_uint*len(types))(*types);self.assertEqual(c.chain_configure(a,len(types)),1)
        for i in range(len(types)):self.assertEqual(c.chain_enable(i,1),1)
    def param(self,slot,t,name,v):
        c=self.c;names=[c.chain_parameter_name(t,i) for i in range(c.chain_parameter_count(t))]
        self.assertEqual(c.chain_set(slot,names.index(name),float(v)),1)
    def play(self,x):
        c=self.c;n=len(x);out=[];X=(ct.c_float*64)();Y=(ct.c_float*64)()
        for b in range(0,n,64):
            m=min(64,n-b)
            for i in range(64):X[i]=x[b+i] if i<m else 0.0
            self.assertEqual(c.chain_process_block(X,Y,64),1);out+=list(Y)[:m]
        return out
    def echo_at(self,y,after):
        """Index of the loudest sample after `after` (the first echo of an impulse)."""
        k=max(range(after,len(y)),key=lambda i:abs(y[i]));return k

    def test_delay_memory_round(self):
        """2026-12-24: PAD is an owner and ANT DELAY's partner; HAVOC's 4,096 words go to the ring's start (an owner
        beside a tail delay or ANT DELAY), its end (beside one block that leaves it free) or the reverb memory; with no
        REVERB, SPACE or SPRING, ANT DELAY, HAVOC or a DUCKVERB may play from the reverb memory. Chains admitted before
        keep their layout."""
        front=lambda *t:self.c.chain_ring_front((ct.c_uint*len(t))(*t),len(t))
        for tail in (DIGI,TAPE,BBD,PING):
            self.assertEqual(self.admits(PAD,tail),1,tail);self.assertEqual(self.layout(PAD,tail),1,tail)
            self.assertEqual(self.admits(HAVOC,tail,REVERB),1,tail);self.assertEqual(self.layout(HAVOC,tail,REVERB),1,tail)
            self.assertEqual(self.admits(HAVOC,tail,SHIMMER),1,tail);self.assertEqual(front(HAVOC,tail,SHIMMER),3,tail)
            self.assertEqual(self.layout(HAVOC,tail,SHIMMER),1,tail)          # the tail delay beside SHIMMER, HAVOC off the ring
        self.assertEqual(self.c.chain_tail_start(PAD,0.0),17006);self.assertEqual(self.c.chain_tail_start(HAVOC,0.0),4096)
        for other in (PAD,HAVOC):
            self.assertEqual(self.admits(other,ANTDLY,SPRING),1,other);self.assertEqual(front(other,ANTDLY,SPRING),0,other)
        for owner in (PITCHDLY,FREEZE,PAD,REVERSE,LOFI,DUCKVERB):
            self.assertEqual(self.admits(HAVOC,owner,REVERB),1,owner);self.assertEqual(self.layout(HAVOC,owner,REVERB),0,owner)
            self.assertEqual(front(HAVOC,owner),0 if owner!=DUCKVERB else 1,owner)   # at the end as with a reverb (DUCKVERB moves, as before)
        for big in (DELAY,DUALECHO,GRAIN,TAPESTOP,SHIMMER,VERBITY2,CLEARCOAT):
            self.assertEqual(self.admits(HAVOC,big,REVERB),0,big)               # no 4,096 words free at the end
            self.assertEqual(self.admits(HAVOC,big),1,big);self.assertEqual(front(HAVOC,big),3,big)
        for owner in (VERBITY2,CLEARCOAT,DELAY,TAPESTOP,PAD):
            self.assertEqual(self.admits(ANTDLY,owner),1,owner);self.assertEqual(front(ANTDLY,owner),2 if owner!=PAD else 0,owner)
            self.assertEqual(self.admits(ANTDLY,owner,SPACE),int(owner==PAD),owner)
        for still in ((DELAY,SHIMMER),(GRAIN,FREEZE),(PAD,PITCHDLY),(TAPESTOP,DIGI),(HAVOC,HAVOC,REVERB),(HAVOC,DELAY,SHIMMER)):
            self.assertEqual(self.admits(*still),0,still)
        self.assertEqual(self.admits(HAVOC,HAVOC),1)                          # one on the ring, one in the reverb memory
        self.assertEqual(front(DUCKVERB,DELAY),1);self.assertEqual(front(DUCKVERB,SHIMMER,ANTDLY),1)   # as before

    def where(self,slot):return self.c.chain_slot_where(slot)
    def test_option_a_pitchdly_and_lofi_share_bit_exact(self):
        """2026-12-24 (option A): with no REVERB, SPACE or SPRING, one PITCH DELAY and one LOFI play side by side over the
        reverb memory and the ring, each bit for bit as alone, and the reverb memory's first words stay untouched."""
        c=self.c;front=lambda *t:c.chain_ring_front((ct.c_uint*len(t))(*t),len(t))
        for ok in ((PITCHDLY,LOFI),(LOFI,PITCHDLY),(PITCHDLY,GAIN,LOFI)):
            self.assertEqual(self.admits(*ok),1,ok);self.assertEqual(front(*ok),4,ok);self.assertEqual(self.layout(*ok),0,ok)
        for no in ((PITCHDLY,LOFI,REVERB),(PITCHDLY,LOFI,SPACE),(PITCHDLY,LOFI,SPRING),(PITCHDLY,LOFI,DIGI),(PITCHDLY,LOFI,ANTDLY),
                   (PITCHDLY,LOFI,HAVOC),(PITCHDLY,LOFI,DUCKVERB),(PITCHDLY,LOFI,LOFI),(PITCHDLY,PITCHDLY,LOFI),(PITCHDLY,REVERSE),
                   (LOFI,FREEZE),(PITCHDLY,PITCHDLY),(LOFI,LOFI)):
            self.assertEqual(self.admits(*no),0,no)
        top=lambda t,n:c.chain_parameter_bound(t,[c.chain_parameter_name(t,i) for i in range(c.chain_parameter_count(t))].index(n),1)
        def pd(s):
            for n,v in ((b'TIME',.7),(b'REGEN',.6),(b'PITCH',.7),(b'MIX',.6)):self.param(s,PITCHDLY,n,v*top(PITCHDLY,n))
        def lf(s):
            for n,v in ((b'DECAY',.8),(b'WEAR',.5),(b'MIX',.6),(b'SIZE',1.0)):self.param(s,LOFI,n,v*top(LOFI,n))
        x=[0.0]*(3*SR)
        for i in range(0,len(x),5000):x[i]=0.6
        for i in range(SR,2*SR):x[i]+=0.2*((i*7919)%200-100)/100.0   # one second of noise: every word written
        def run(types,setup,check=None,inp=None):
            self.configure(*types);setup();self.play([0.0]*4096);y=self.play(x if inp is None else inp)
            if check:check()
            self.assertEqual(c.chain_faults(),0);return y
        a=run((PITCHDLY,),lambda:pd(0),lambda:self.assertEqual(self.where(0),1))
        ab=run((LOFI,),lambda:lf(0),lambda:self.assertEqual(self.where(0),1),inp=a)
        n=c.chain_reverb_words()-2506
        def both():
            pd(0);lf(1);c.chain_reverb_fill(777)
        y=run((PITCHDLY,LOFI),both,lambda:[self.assertEqual(self.where(0),7),self.assertEqual(self.where(1),6),
                                            self.assertEqual(c.chain_reverb_count(777,0,n),n)])
        self.assertEqual(y,ab)                                                   # PITCH DELAY alone, then LOFI alone
        self.assertGreater(max(abs(u-v) for u,v in zip(a,x)),0.05);self.assertGreater(max(abs(u-v) for u,v in zip(ab,a)),0.05)   # both wet
        b=run((LOFI,),lambda:lf(0));ba=run((PITCHDLY,),lambda:pd(0),inp=b)
        self.assertEqual(run((LOFI,PITCHDLY),lambda:[lf(0),pd(1)],lambda:[self.assertEqual(self.where(0),6),self.assertEqual(self.where(1),7)]),ba)
        # route changes: LOFI leaves (PITCH DELAY back on the ring), comes back (side by side again), a reverb is refused
        types=(ct.c_uint*9)(PITCHDLY,LOFI,*[EMPTY]*7);order=(ct.c_uint*9)(*range(9))
        self.configure(PITCHDLY,LOFI);self.assertEqual((self.where(0),self.where(1)),(7,6))
        types[1]=EMPTY;self.assertEqual(c.chain_route(types,order,9),1);self.play([0.0]*4096);self.assertEqual(self.where(0),1)
        types[1]=LOFI;self.assertEqual(c.chain_route(types,order,9),1);self.play([0.0]*4096);self.assertEqual((self.where(0),self.where(1)),(7,6))
        types[2]=REVERB;self.assertEqual(c.chain_route(types,order,9),0)
        types[2]=EMPTY;types[1]=DIGI;self.assertEqual(c.chain_route(types,order,9),1);self.play([0.0]*4096)
        self.assertEqual(c.chain_transition(),0);self.assertEqual(self.where(0),1)
        self.assertEqual(c.chain_faults(),0)

    def test_havoc_and_antdly_places_are_bit_exact(self):
        """HAVOC and ANT DELAY play the same samples wherever the binder puts them, and leave the others' words alone."""
        c=self.c;x=[0.0]*(SR//2)
        for i in range(0,len(x),4000):x[i]=0.6
        def run(types,setup,check=None,inp=None):
            self.configure(*types);setup();self.play([0.0]*4096);y=self.play(x if inp is None else inp)
            if check:check()
            self.assertEqual(c.chain_faults(),0);return y
        hv=lambda:[self.param(0,HAVOC,b'HOLD',1),self.param(0,HAVOC,b'TIME',85)]
        alone=run((HAVOC,),hv,lambda:self.assertEqual(self.where(0),1))
        def mix0(t):
            def f():hv();self.param(1,t,b'MIX',0)
            return f
        self.assertEqual(run((HAVOC,PITCHDLY,REVERB),lambda:[mix0(PITCHDLY)(),c.chain_enable(2,0)],lambda:self.assertEqual(self.where(0),3)),alone)   # at the end
        self.assertEqual(run((HAVOC,DELAY),mix0(DELAY),lambda:self.assertEqual(self.where(0),2)),alone)               # reverb memory
        self.assertEqual(run((HAVOC,DIGI,REVERB),lambda:[hv(),c.chain_enable(1,0),c.chain_enable(2,0)],lambda:self.assertEqual(self.where(0),1)),alone)
        an=lambda s:lambda:[self.param(s,ANTDLY,b'LEVEL',100),self.param(s,ANTDLY,b'REPEAT',60)]
        ant=run((ANTDLY,),an(0),lambda:self.assertEqual(self.where(0),1))
        self.assertEqual(run((DELAY,ANTDLY),lambda:[self.param(0,DELAY,b'MIX',0),an(1)()],lambda:self.assertEqual(self.where(1),4)),ant)
        # DELAY beside ANT DELAY in the reverb memory: DELAY alone, bit for bit, and its ring untouched by ANT DELAY
        top=lambda t,n:c.chain_parameter_bound(t,[c.chain_parameter_name(t,i) for i in range(c.chain_parameter_count(t))].index(n),1)
        dl=lambda:[self.param(0,DELAY,b'MIX',.6*top(DELAY,b'MIX')),self.param(0,DELAY,b'FEEDBACK',.7*top(DELAY,b'FEEDBACK'))]
        d1=run((DELAY,),dl);d2=run((DELAY,ANTDLY),lambda:[dl(),an(1)()],lambda:self.assertEqual(self.where(1),4))
        self.assertEqual(run((ANTDLY,),an(0),inp=d1),d2)                       # DELAY alone, then ANT DELAY alone
        # route changes: HAVOC beside DELAY plays from the reverb memory; SPRING joins in DELAY's place with PITCH DELAY,
        # HAVOC moves to the ring's end; without the reverb it stays there (the layout of before comes first)
        types=(ct.c_uint*9)(HAVOC,DELAY,*[EMPTY]*7);order=(ct.c_uint*9)(*range(9))
        self.configure(HAVOC,DELAY);self.assertEqual(self.where(0),2)
        types[1]=PITCHDLY;types[2]=SPRING;self.assertEqual(c.chain_route(types,order,9),1);self.play([0.0]*4096)
        self.assertEqual(c.chain_transition(),0);self.assertEqual(self.where(0),3)
        types[2]=EMPTY;self.assertEqual(c.chain_route(types,order,9),1);self.play([0.0]*4096);self.assertEqual(self.where(0),3)
        types[1]=DELAY;self.assertEqual(c.chain_route(types,order,9),1);self.play([0.0]*4096);self.assertEqual(self.where(0),2)
        self.assertEqual(c.chain_faults(),0)

    def test_pairing_rule(self):
        for owner in (SHIMMER,FREEZE,REVERSE,LOFI,DUCKVERB,PITCHDLY,VERBITY2,CLEARCOAT):
            for tail in (DIGI,TAPE,BBD,PING):
                self.assertEqual(self.admits(owner,GAIN,tail),1,(owner,tail))
                self.assertEqual(self.admits(tail,owner),1,(tail,owner))
                self.assertEqual(self.admits(owner,tail,ANTDLY,REVERB),0,(owner,tail))   # one user of the free end
                self.assertEqual(self.admits(owner,tail,ANTDLY),1,(owner,tail))   # 2026-12-24: ANT DELAY in the reverb memory
        for pair in ((DIGI,TAPE),(BBD,PING),(DELAY,SHIMMER),(DUALECHO,LOFI),(SHIMMER,LOFI),(VERBITY2,CLEARCOAT),
                     (DIGI,SHIMMER,TAPE),(DIGI,SHIMMER,LOFI),(ANTDLY,DIGI,SPACE),(ANTDLY,ANTDLY)):
            self.assertEqual(self.admits(*pair),0,pair)
        for ok in ((DIGI,),(SHIMMER,ANTDLY),(DUCKVERB,ANTDLY),(ANTDLY,),(DELAY,),(GAIN,EMPTY)):
            self.assertEqual(self.admits(*ok),1,ok)

    def test_room_and_caps(self):
        c=self.c
        self.assertEqual([c.chain_tail_start(t,0.0) for t in (SHIMMER,FREEZE,REVERSE,PITCHDLY,LOFI,DUCKVERB,VERBITY2,CLEARCOAT)],
                         [15360,17634,8192,16384,8192,4096,20520,10586])   # SHIMMER STD in 15,360, REVERSE STD in 8,192 (2026-12-20, option 1)
        self.assertEqual([c.chain_tail_start(t,1.0) for t in (VERBITY2,CLEARCOAT,REVERSE,SHIMMER)],[8736,21142,16384,18432])   # VERBITY2 STD, CLEARCOAT HQ, REVERSE HQ, SHIMMER HQ
        ms=lambda tail,start,rate=24.0:c.chain_tail_most(tail,start)/rate
        self.assertAlmostEqual(ms(DIGI,4096),749.5,places=0)      # DUCKVERB: near the full 800 ms
        self.assertAlmostEqual(ms(DIGI,18432),152.2,places=0)     # SHIMMER HQ: ANT DELAY's room
        self.assertAlmostEqual(ms(DIGI,15360),280.2,places=0)     # SHIMMER STD
        self.assertGreater(ms(DIGI,8736),550.0)                   # VERBITY2 STD
        self.assertGreater(ms(DIGI,10586),475.0)                   # CLEARCOAT STD
        self.assertAlmostEqual(ms(BBD,8192),300.0,places=0)       # BBD's full 300 ms in its 8,192-word ring beside LOFI
        self.assertLess(ms(BBD,16384),200.0)                      # a 4,096-word ring beside REVERSE HQ
        self.assertAlmostEqual(ms(PING,4096),374.8,places=0)

    def test_binding_and_role_changes(self):
        c=self.c;self.configure(SHIMMER,DIGI)
        self.assertEqual(c.chain_tail_slot(),1);self.assertEqual(c.chain_slot_ring(1),0);self.assertEqual(c.chain_slot_ring(0),1)
        self.configure(DIGI)
        self.assertEqual(c.chain_tail_slot(),255);self.assertEqual(c.chain_slot_ring(0),1)
        # a route change: SHIMMER joins, DIGI moves to the free end; SHIMMER leaves, DIGI gets the ring back
        types=(ct.c_uint*9)(DIGI,SHIMMER,*[EMPTY]*7);order=(ct.c_uint*9)(*range(9))
        self.assertEqual(c.chain_route(types,order,9),1);self.play([0.0]*4096)
        self.assertEqual(c.chain_transition(),0);self.assertEqual(c.chain_tail_slot(),0);self.assertEqual(c.chain_slot_ring(0),0)
        types[1]=EMPTY;self.assertEqual(c.chain_route(types,order,9),1);self.play([0.0]*4096)
        self.assertEqual(c.chain_tail_slot(),255);self.assertEqual(c.chain_slot_ring(0),1)
        self.assertEqual(c.chain_faults(),0)

    def tail_echo(self,owner,tail,time_ms,owner_setup=None):
        """Owner (MIX 0) then the tail delay with one echo at TIME: where the echo of an impulse lands (samples)."""
        self.configure(owner,tail)
        self.param(0,owner,b'MIX',0)
        if owner_setup:owner_setup()
        names={DIGI:(b'TIME',b'F.BACK',b'E.LEVEL'),TAPE:(b'TIME',b'REPEAT',b'MIX'),BBD:(b'RATE',b'INTENS',b'ECHO'),PING:(b'TIME',b'F.BACK',b'E.LEVEL')}[tail]
        self.param(1,tail,names[0],time_ms);self.param(1,tail,names[1],0);self.param(1,tail,names[2],100)
        if tail==TAPE:self.param(1,tail,b'WOW',0)
        x=[0.0]*(SR*2);x[2000]=1.0
        self.play([0.0]*SR)            # glide settled, owner cleared
        y=self.play(x);return self.echo_at(y,2400)-2000

    def layout(self,*types):
        a=(ct.c_uint*len(types))(*types);return self.c.chain_ring_layout(a,len(types))
    def test_duckverb_moves_to_the_reverb_memory(self):
        """2026-12-20 (option 2): with no REVERB, SPACE or SPRING, one DUCKVERB beside another delay-memory block plays
        from the reverb workspace, unless it is the owner beside one tail delay (that pair stays as before)."""
        REVERB,SPACE,SPRING=8,19,20
        for other in (DELAY,SHIMMER,FREEZE,LOFI,VERBITY2,CLEARCOAT,DUALECHO,PITCHDLY,DUCKVERB):
            self.assertEqual(self.admits(DUCKVERB,other),1,other);self.assertEqual(self.layout(DUCKVERB,other),2,other)
            self.assertEqual(self.admits(DUCKVERB,other,REVERB),0,other)   # a reverb keeps its memory
        for tail in (DIGI,TAPE,BBD,PING):
            self.assertEqual(self.layout(DUCKVERB,tail),1,tail)              # the old pair, unchanged
            self.assertEqual(self.layout(DUCKVERB,tail,SPRING),1,tail)
            self.assertEqual(self.admits(DUCKVERB,SHIMMER,tail),1,tail);self.assertEqual(self.layout(DUCKVERB,SHIMMER,tail),3,tail)
            self.assertEqual(self.admits(DUCKVERB,DELAY,tail),0,tail)        # DELAY is no owner
        self.assertEqual(self.admits(DUCKVERB,SHIMMER,ANTDLY),1);self.assertEqual(self.layout(DUCKVERB,SHIMMER,ANTDLY),2)
        self.assertEqual(self.admits(DUCKVERB,DELAY,ANTDLY),0)                # DELAY fills ANT DELAY's tail
        self.assertEqual(self.admits(DUCKVERB,ANTDLY),1);self.assertEqual(self.layout(DUCKVERB,ANTDLY),0)
        self.assertEqual(self.admits(DUCKVERB,DUCKVERB,DUCKVERB),0)
        self.assertEqual(self.admits(DUCKVERB,DELAY,SHIMMER),0)
        for alone in ((DUCKVERB,),(DUCKVERB,SPACE)):
            self.assertEqual(self.layout(*alone),0,alone)
        self.assertEqual(self.admits(DUCKVERB,FREEZE,SPACE),0)                # two owners, the reverb keeps its memory

    def test_duckverb_on_the_reverb_memory_plays_and_leaves_the_ring_alone(self):
        c=self.c;x=[0.0]*SR;x[1000]=0.8
        self.configure(DUCKVERB,GAIN);self.param(0,DUCKVERB,b'MIX',60);self.param(0,DUCKVERB,b'DUCK',0)
        a=self.play([0.0]*4096)+self.play(x)
        self.assertEqual(c.chain_duck_rev(),0);self.assertEqual(c.chain_slot_ring(0),1)
        self.configure(DUCKVERB,FREEZE);self.param(0,DUCKVERB,b'MIX',60);self.param(0,DUCKVERB,b'DUCK',0);self.assertEqual(c.chain_enable(1,0),1)
        self.assertEqual(c.chain_duck_rev(),1);self.assertEqual(c.chain_slot_ring(0),0);self.assertEqual(c.chain_slot_ring(1),1)
        b=self.play([0.0]*4096)+self.play(x)
        self.assertGreater(max(abs(v) for v in b[4096+1200:]),0.002)           # the hall rings
        self.assertEqual(a,b)                                                  # the same hall as on the ring
        # a route change: REVERB in place of FREEZE gives DUCKVERB the ring back (empty again)
        types=(ct.c_uint*9)(DUCKVERB,8,*[EMPTY]*7);order=(ct.c_uint*9)(*range(9))
        self.assertEqual(c.chain_route(types,order,9),1);self.play([0.0]*4096)
        self.assertEqual(c.chain_duck_rev(),0);self.assertEqual(c.chain_slot_ring(0),1)
        types[1]=FREEZE;self.assertEqual(c.chain_route(types,order,9),1);self.play([0.0]*4096)
        self.assertEqual(c.chain_duck_rev(),1);self.assertEqual(c.chain_slot_ring(0),0)
        self.assertEqual(c.chain_faults(),0)

    def test_digi_beside_duckverb_keeps_full_time(self):
        d=self.tail_echo(DUCKVERB,DIGI,700);self.assertAlmostEqual(d/SR*1000,700,delta=2)
    def test_digi_beside_shimmer_follows_its_quality(self):
        d=self.tail_echo(SHIMMER,DIGI,600);self.assertAlmostEqual(d/SR*1000,280.2,delta=2)   # STD: 15,360 words
        d=self.tail_echo(SHIMMER,DIGI,600,lambda:self.param(0,SHIMMER,b'QUALITY',1));self.assertAlmostEqual(d/SR*1000,152.2,delta=2)   # HQ
    def test_bbd_beside_reverse_follows_its_quality(self):
        d=self.tail_echo(REVERSE,BBD,300);self.assertAlmostEqual(d/SR*1000,300,delta=3)     # STD: BBD's whole 8,192-word ring
        d=self.tail_echo(REVERSE,BBD,300,lambda:self.param(0,REVERSE,b'QUALITY',1));self.assertAlmostEqual(d/SR*1000,170.2,delta=3)   # HQ: 4,096
    def test_ping_beside_lofi_keeps_its_time(self):
        d=self.tail_echo(LOFI,PING,280);self.assertAlmostEqual(d/SR*1000,280,delta=2)
    def test_clearcoat_hq_starts_from_an_empty_ring(self):
        """2026-12-23: the largest room's last line ends on an odd word, which was not cleared: an old sample sounded once."""
        self.configure(CLEARCOAT);self.param(0,CLEARCOAT,b'SELECT',0);self.param(0,CLEARCOAT,b'QUALITY',1);self.param(0,CLEARCOAT,b'MIX',100);self.play([0.0]*SR)
        self.c.chain_ring_fill(0x3000,21140,22088);self.param(0,CLEARCOAT,b'SELECT',16)
        self.assertEqual(max(map(abs,self.play([0.0]*SR))),0.0)
    def test_tape_follows_verbity2_quality(self):
        c=self.c
        d=self.tail_echo(VERBITY2,TAPE,500,lambda:self.param(0,VERBITY2,b'QUALITY',1));self.assertAlmostEqual(d/SR*1000,500,delta=3)   # STD: room for 500 ms
        self.param(0,VERBITY2,b'QUALITY',0)                                   # HQ: the room shrinks to ~65 ms
        self.play([0.0]*SR);x=[0.0]*SR;x[2000]=1.0;y=self.play(x)
        self.assertAlmostEqual((self.echo_at(y,2100)-2000)/SR*1000,65,delta=3)

    def test_tail_delay_leaves_the_owner_alone(self):
        """SHIMMER's output is the same with a silent tail DIGI after it as with nothing after it."""
        import random
        rnd=random.Random(5);x=[0.3*(rnd.random()-0.5) for _ in range(SR)]
        self.configure(SHIMMER,GAIN);self.param(0,SHIMMER,b'MIX',60);a=self.play(x)
        self.configure(SHIMMER,DIGI);self.param(0,SHIMMER,b'MIX',60);self.param(1,DIGI,b'E.LEVEL',0);self.param(1,DIGI,b'TIME',800)
        b=self.play(x)
        self.assertEqual(a,b)
        # 2026-12-24: PAD (HOLD on, it rings) and HAVOC as owners: the same with a silent tail DIGI after them
        for owner,setup in ((PAD,lambda:[self.param(0,PAD,b'HOLD',1),self.param(0,PAD,b'LEVEL',80)]),(HAVOC,lambda:self.param(0,HAVOC,b'HOLD',1))):
            with self.subTest(owner=owner):
                self.configure(owner,GAIN);setup();a=self.play(x)
                self.configure(owner,DIGI,REVERB);setup();self.param(1,DIGI,b'E.LEVEL',0);self.param(1,DIGI,b'TIME',800)
                self.assertEqual(self.c.chain_enable(2,0),1);b=self.play(x)
                self.assertEqual(a,b);self.assertNotEqual(max(abs(v) for v in a[SR//2:]),0.0)
        # and DIGI runs as PAD's tail delay (in the ring's free end)
        self.configure(PAD,DIGI);self.param(1,DIGI,b'TIME',800);self.param(1,DIGI,b'F.BACK',90)
        self.play(x);self.assertEqual(self.c.chain_tail_slot(),1)

    def test_std_windows_stay_inside(self):
        """VERBITY2 and CLEARCOAT STD (with their clears) never write after their window, where a tail delay lives."""
        c=self.c
        for owner,q,w in ((VERBITY2,1,8736),(CLEARCOAT,0,10586),(CLEARCOAT,1,21142)):
            with self.subTest(owner=owner):
                self.configure(owner);self.param(0,owner,b'QUALITY',q);self.param(0,owner,b'MIX',100)
                c.chain_ring_fill(0x1234,w,22088)
                import random
                rnd=random.Random(1);self.play([0.5*(rnd.random()-0.5) for _ in range(SR*2)])
                self.assertEqual(c.chain_ring_count(0x1234,w,22088),22088-w)
                self.assertGreater(22088-c.chain_ring_count(0,0,w)-0,100)   # the window itself is in use

    def test_clearcoat_starts_empty_beside_a_tail_delay(self):
        """2026-12-20 (ring parts): on the pedal CLEARCOAT runs another kernel beside a tail delay, which lays out the ring
        differently, so it starts empty when a tail delay joins or leaves it (engine/chain.h frost_ring_bind,
        engine/metadata.h frost_ring_owner_parts, the owners with a ring part in firmware/dsp/firmware.h)."""
        import random,re
        c=self.c;order=(ct.c_uint*9)(*range(9));rnd=random.Random(3)
        self.configure(CLEARCOAT);self.param(0,CLEARCOAT,b'MIX',100);self.param(0,CLEARCOAT,b'QUALITY',0)
        self.play([0.4*(rnd.random()-0.5) for _ in range(SR)])
        self.assertLess(c.chain_ring_count(0,0,9728),100)              # the reverb fills its window
        types=(ct.c_uint*9)(CLEARCOAT,DIGI,*[EMPTY]*7);self.assertEqual(c.chain_route(types,order,9),1);self.play([0.0]*4096)
        self.assertEqual(c.chain_tail_slot(),1)
        self.assertEqual(c.chain_ring_count(0,0,9728),9728)            # empty, then silence
        self.assertEqual(c.chain_faults(),0)
        meta=(ROOT/'engine/metadata.h').read_text(encoding='utf-8');fw=(ROOT/'firmware/dsp/firmware.h').read_text(encoding='utf-8')
        owners=set(re.findall(r'type\s*==\s*FROST_(\w+)',re.search(r'frost_ring_owner_parts\(unsigned type\)\s*\{\s*return\s+([^;]*);',meta).group(1)))
        parts=set(re.findall(r'M\(\s*\w+_ring,\s*FROST_(\w+),',re.search(r'#define FROST_OVL_RING_MODULES\(M\)(?:[^\n]*\\\n)*[^\n]*',fw).group(0)))
        self.assertEqual(owners,parts-{'DD3','DM2','TAPE','PINGPONG','DUCKVERB'})   # ring parts beyond the tail delays (and DUCKVERB's, which moves) reset when they switch
