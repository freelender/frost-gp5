"""Global output EQ: frequency response, neutral bypass, glide and atomic protocol."""
import ctypes as ct,cmath,math,os,struct,sys,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
from host import build
class GlobalEqTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.c=ct.CDLL(str(build(ROOT/('build/global_eq.dll' if os.name=='nt' else 'build/global_eq.so'),ROOT/'tests/global_eq_host.c')))
        cls.c.eq_process.argtypes=[ct.POINTER(ct.c_float),ct.c_uint]
        cls.c.eq_side.argtypes=[ct.POINTER(ct.c_float),ct.c_uint]
        cls.c.eq_hz.restype=cls.c.eq_q.restype=ct.c_float
    def setUp(self):self.c.eq_init()
    def command(self,db=(0,0,0),op=1,token=1,version=1):
        q=struct.pack('<HHIIIiii',0x7f50,28,version,token,op,*db);a=(ct.c_uint8*28)(*q);b=(ct.c_uint8*32)()
        self.c.eq_command(a,28,b)
        return struct.unpack('<HHIIIiiiI',bytes(b))
    def bands(self,settings):
        words=[hz | q<<15 | (int(gain/10)+12)<<25 | shape<<30 for hz,q,gain,shape in settings]
        gains=bytes(gain%256 for _,_,gain,_ in settings)
        frame=struct.pack('<HHII',0x7f50,28,3,1)+bytes([1])+gains+struct.pack('<III',*words)
        out=(ct.c_uint8*32)()
        self.c.eq_command((ct.c_uint8*28).from_buffer_copy(frame),28,out)
        self.assertEqual(out[12],0)
        return bytes(out)
    def test_flat_frequency_q_and_shape_updates_are_free_and_exact(self):
        c=self.c
        settings=[(70,110,0,0),(1200,850,0,2),(15000,25,0,1)]
        self.bands(settings)
        self.assertEqual((c.eq_active(),c.eq_charge()),(0,0))
        for i,(hz,q,_,shape) in enumerate(settings):
            self.assertEqual((c.eq_hz(i),c.eq_q(i),c.eq_shape(i)),(hz,q,shape))
        x=[ct.c_float(.2*math.sin(i*.19)).value for i in range(64)]
        self.assertEqual(self.run_audio(x),x)
        side=(ct.c_float*64)(*x);c.eq_side(side,64);self.assertEqual(list(side),x)
        self.bands([(hz,q,60 if i==0 else 0,shape) for i,(hz,q,_,shape) in enumerate(settings)])
        self.assertEqual((c.eq_active(),c.eq_charge()),(2,1))
    def test_reservation_until_gain_glide_stops_even_with_moving_frequency(self):
        c=self.c;self.command((12,-12,6));self.run_audio([0.]*8192)
        self.assertEqual((c.eq_active(),c.eq_charge()),(1,1))
        self.bands([(18000,1000,0,0),(20,25,0,0),(3000,1000,0,2)])
        self.assertEqual((c.eq_active(),c.eq_charge()),(2,1))
        for _ in range(128):
            self.run_audio([.01]*64)
            self.assertEqual(c.eq_charge(),int(bool(c.eq_active())))
            if not c.eq_active():break
        self.assertEqual((c.eq_active(),c.eq_charge()),(0,0))
        self.assertEqual(c.eq_hz(0),18000);self.assertEqual(c.eq_q(0),1000)
    def test_immediate_cancel_before_first_block_releases_without_glide(self):
        c=self.c;self.command((12,0,0));self.assertEqual(c.eq_charge(),1)
        self.command();self.assertEqual((c.eq_active(),c.eq_charge()),(0,0))
    def test_reinitialization_and_mid_nonfinite_recovery_release(self):
        c=self.c;self.command((6,0,0));c.eq_init()
        self.assertEqual((c.eq_active(),c.eq_charge()),(0,0))
        self.command((6,0,0));self.run_audio([0.]*8192)
        a=(ct.c_float*64)();a[0]=math.nan
        self.assertEqual(c.eq_process(a,64),0)
        self.assertEqual((c.eq_active(),c.eq_charge()),(0,0))
        self.command((6,0,0));self.assertEqual(c.eq_charge(),1)
        # A side-only fault clears the side history, but leaves the paid EQ running.
        self.run_audio([0.]*8192);side=(ct.c_float*64)();side[0]=math.inf;c.eq_side(side,64)
        self.assertEqual((c.eq_active(),c.eq_charge()),(1,1))
        self.assertTrue(all(math.isfinite(x) for x in side))
    def run_audio(self,x):
        a=(ct.c_float*len(x))(*x);self.assertEqual(self.c.eq_process(a,len(x)),1);return list(a)
    def amplitude(self,x,hz):
        return 2*abs(sum(v*cmath.exp(-2j*math.pi*hz*i/48000) for i,v in enumerate(x)))/len(x)
    def test_neutral_is_exact_and_return_to_neutral_settles(self):
        x=[.2*math.sin(i*.19) for i in range(12000)]
        self.assertEqual(self.run_audio(x),[ct.c_float(v).value for v in x])
        self.command((12,-12,6));self.run_audio(x);self.command();self.run_audio([0.]*16384)
        self.assertEqual(self.run_audio(x),[ct.c_float(v).value for v in x])
    def test_frequency_response_matches_independent_complex_transfer(self):
        for band,hz in [(0,100),(1,800),(2,8000)]:
            for db in [-12,12]:
                with self.subTest(band=band,db=db):
                    self.c.eq_init();g=[1.]*3;g[band]=10**(db/20);knobs=[0]*3;knobs[band]=db;self.command(knobs)
                    self.run_audio([0.]*8192)
                    x=[.03*math.sin(2*math.pi*hz*i/48000) for i in range(48000)]
                    y=self.run_audio(x)
                    A=10**(db/40);k=math.sqrt(2)
                    fc=(250,791,2500)[band]
                    w=1j*math.tan(math.pi*hz/48000)/math.tan(math.pi*fc/48000)
                    if band==0:
                        expected=abs((w*w+k*math.sqrt(A)*w+A)/(w*w+k/math.sqrt(A)*w+1/A))
                    elif band==1:
                        expected=abs((w*w+k*A*w+1)/(w*w+k/A*w+1))
                    else:
                        expected=abs((A*A*w*w+k*A*math.sqrt(A)*w+A)/(w*w+k*math.sqrt(A)*w+A))
                    measured=self.amplitude(y[24000:],hz)/self.amplitude(x[24000:],hz)
                    self.assertAlmostEqual(20*math.log10(measured/expected),0,delta=.03)
    def test_malformed_or_invalid_write_is_atomic(self):
        self.assertEqual(self.command((4,-3,2))[4],0)
        for db in [(13,0,0),(0,-13,0),(0,0,2147483647)]:
            self.assertEqual(self.command(db)[4],10)
            self.assertEqual(self.command(op=0)[5:8],(4,-3,2))
        self.assertEqual(self.command(token=0)[4],4)
        self.assertEqual(self.command(version=4)[4],3)
        self.assertEqual(self.command(op=8)[4],5)
    def test_precise_bands_round_trip_and_invalid_writes_are_atomic(self):
        bands = [(350, 71, -25, 1), (900, 120, 47, 0), (3200, 71, 11, 2)]
        words = [hz | q << 15 | (int(gain/10)+12) << 25 | shape << 30 for hz,q,gain,shape in bands]
        gains = bytes(gain % 256 for _,_,gain,_ in bands)
        frame = struct.pack('<HHII',0x7f50,28,3,1) + bytes([1]) + gains + struct.pack('<III',*words)

        def send(data):
            out=(ct.c_uint8*32)()
            self.c.eq_command((ct.c_uint8*28).from_buffer_copy(data),28,out)
            return bytes(out)

        reply=send(frame)
        self.assertEqual(reply[12:16],bytes(4))
        self.assertEqual(reply[16:28],frame[16:28])
        self.assertEqual(reply[28:31],gains)
        invalid=frame[:13]+bytes([121])+frame[14:]
        rejected=send(invalid)
        self.assertEqual(rejected[12],10)
        self.assertEqual(rejected[16:31],reply[16:31])

    def test_flat_skips_kernel_and_steady_gains_stop_recomputing(self):
        self.assertLessEqual(self.c.eq_state_bytes(),168)
        self.assertEqual(self.c.eq_active(),0)
        self.command();self.assertEqual(self.c.eq_active(),0)
        self.command((6,-3,2));self.assertEqual(self.c.eq_active(),2)
        self.run_audio([0.]*16384);self.assertEqual(self.c.eq_active(),1)
        self.command((6,-3,2));self.assertEqual(self.c.eq_active(),1)
        self.command();self.assertEqual(self.c.eq_active(),2)
        self.run_audio([0.]*16384);self.assertEqual(self.c.eq_active(),0)

class GlobalEqAdmissionTests(unittest.TestCase):
    """Real DSP-admission path with the controller+DSP fixture (not a mock charge)."""
    @classmethod
    def setUpClass(cls):
        import frost_layout as L
        cls.n=L.N
        cls.c=ct.CDLL(str(build(ROOT/('build/global_eq_admit.dll' if os.name=='nt' else 'build/global_eq_admit.so'),
                               ROOT/'tests/slot_editor_host.c',includes=[ROOT/'tests/stubs'])))
        cls.c.ge_wire.argtypes=[ct.c_uint,ct.POINTER(ct.c_uint8),ct.c_uint]
        cls.c.ge_eq_route.argtypes=[ct.POINTER(ct.c_uint)]
        cls.c.ge_load_estimate.argtypes=[ct.POINTER(ct.c_uint)]
    def setUp(self):
        self.c.ge_load_budget(0xffffffff);self.c.ge_init();self.c.ge_pump(100)
        self.c.ge_load_budget(self.c.ge_load_default())
        self.light=(ct.c_uint*self.n)(0,*([255]*(self.n-1)))
        self.heavy=(ct.c_uint*self.n)(*([10]*5+[255]*(self.n-5)))
        cost=self.c.ge_load_estimate(self.heavy)
        self.assertLessEqual(cost,self.c.ge_load_default())
        self.assertGreater(cost+15000,self.c.ge_load_default())
    def tearDown(self):
        self.c.ge_load_budget(0xffffffff)
    def wire(self,frame):
        q=(ct.c_uint8*len(frame)).from_buffer_copy(frame)
        self.assertEqual(self.c.ge_wire(0x7f50,q,len(frame)),1)
        reply=bytes(self.c.ge_response_byte(i) for i in range(self.c.ge_response_bytes()))
        return struct.unpack_from('<I',reply,12)[0]
    def gains(self,*db):
        return self.wire(struct.pack('<HHIIIiii',0x7f50,28,1,1,1,*db))
    def flat_bands(self):
        words=[hz | q<<15 | 12<<25 | shape<<30 for hz,q,shape in [(100,90,0),(900,100,1),(4000,100,2)]]
        return self.wire(struct.pack('<HHII',0x7f50,28,3,1)+bytes([1,0,0,0])+struct.pack('<III',*words))
    def settle_route(self):
        for _ in range(500):
            if not self.c.ge_transition():return
            self.c.ge_audio(1)
        self.fail('DSP route did not settle')
    def test_near_limit_route_and_preset_wait_for_eq_glide(self):
        c=self.c;self.assertEqual(c.ge_eq_route(self.heavy),0);self.settle_route()
        self.assertEqual(c.ge_eq_capture(),1)
        self.assertEqual(c.ge_eq_route(self.light),0);self.settle_route()
        self.assertEqual(self.gains(12,-8,4),0)
        c.ge_audio(100);self.assertEqual((c.ge_eq_active(),c.ge_eq_reserve()),(1,15000))
        self.assertEqual(self.gains(0,0,0),0)
        self.assertEqual((c.ge_eq_active(),c.ge_eq_reserve()),(2,15000))
        self.assertEqual(c.ge_eq_route(self.heavy),21)
        self.assertEqual(c.ge_eq_recall(),21)
        c.ge_audio(100);self.assertEqual((c.ge_eq_active(),c.ge_eq_reserve()),(0,0))
        self.assertEqual(c.ge_eq_recall(),15);self.settle_route()
        self.assertEqual(self.gains(4,0,0),21)
        self.assertEqual((c.ge_eq_active(),c.ge_eq_reserve()),(0,0))
        self.assertEqual(self.flat_bands(),0)
        self.assertEqual((c.ge_eq_active(),c.ge_eq_reserve()),(0,0))
    def test_transition_flat_edits_fault_reset_and_new_admission(self):
        c=self.c
        self.assertEqual(c.ge_eq_route(self.light),0)
        self.assertTrue(c.ge_transition())
        self.assertEqual(self.gains(6,0,0),12)
        self.assertEqual(self.flat_bands(),0)
        self.assertEqual((c.ge_eq_active(),c.ge_eq_reserve()),(0,0))
        self.settle_route()
        self.assertEqual(self.gains(6,0,0),0)
        c.ge_audio(100)
        self.assertEqual((c.ge_eq_active(),c.ge_eq_reserve()),(1,15000))
        self.assertEqual(c.ge_eq_bad_mid(),0)
        self.assertEqual((c.ge_eq_active(),c.ge_eq_reserve()),(0,0))
        self.assertEqual(self.gains(6,0,0),0)
        c.ge_dsp_reset()
        self.assertEqual((c.ge_eq_active(),c.ge_eq_reserve()),(0,0))

if __name__=='__main__':unittest.main()
