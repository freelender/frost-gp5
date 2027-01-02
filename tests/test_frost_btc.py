"""Frost's own Bluetooth Classic link (firmware/controller/frost_btc.c) against a simulated radio and caller."""
import ctypes as ct
import hashlib
import os
from pathlib import Path
import random
import struct
import sys
import unittest
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
from host import build
NAMES='''calls fhs fhs_bad unfinished first first_none links lost offset fine_lt link_ms link_ms_most windows synced missed late
poll null lmp other bad last_status last_lmp gap_most errors why where resets skipped irqs half half_fhs
put sent dropped repeats ops0 ops1 ops2 ops3 searched quiet64 quiet128 quiet256 quiet512 quiet_slots quiet_heard'''.split()
OFF,SCAN,FIRST,LINK,GAVE_UP=range(5)
CLK=0x7FFFFFF

class FrostBtc(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        c=cls.c=ct.CDLL(str(build(ROOT/('build/frost_btc'+('.dll' if os.name=='nt' else '.so')),ROOT/'tests/frost_btc_host.c',
            flags=('-DFROST_LMP_HOST',*(str(ROOT/'firmware/controller'/n) for n in('frost_lmp.c','frost_ssp.c','frost_l2cap.c','frost_sdp.c','frost_avdtp.c','frost_a2dp.c'))))))
        c.sim_start.argtypes=[ct.c_uint32,ct.c_uint32,ct.c_double,ct.c_double,ct.c_int,ct.c_double]
        c.sim_run.argtypes=[ct.c_double,ct.c_double]
        c.h_stir.argtypes=[ct.c_uint32,ct.c_uint32];c.h_random_state.restype=ct.c_uint32
        c.sim_true_offset.restype=c.sim_reg.restype=ct.c_uint32
    def start(self,our=1000,theirs=777778,phase=300.0,ppm=0.0,every=1,delay=60.0):
        self.c.sim_start(our,theirs,phase,ppm,every,delay)
    def set(self,call=0,silent=0,wedge=0,fault=0,parity=0,corrupt=0,only=0):self.c.sim_set(call,silent,wedge,fault,parity,corrupt,only)
    def run_ms(self,ms,loop=200.0):self.c.sim_run(ms,loop)
    def report(self):
        words=[]
        for page in (0,1,2):
            p=(ct.c_uint8*72)();self.assertEqual(self.c.sim_report(p,page),72)
            b=bytes(p);self.assertEqual(b[:4],bytes((0x7E,0x5B,0x0E,page)));words+=struct.unpack('<16I',b[8:])
        r=dict(zip(NAMES,words));r['state']=b[4];return r

    def test_the_place_of_a_packet_at_the_edges_of_our_slot(self):
        o,p=ct.c_uint32(),ct.c_uint32()
        for clk,at,f,off,place in ((100,40,68,60,0),(100,40,67,61,624),(100,40,0,61,557),(100,40,624,60,556),(100,40,692,60,624),
                                   (100,40,693,59,0),(3,CLK,68,4,0),(0,1,68,CLK,0),(0,1,0,0,557)):
            self.c.h_sync(clk,at,f,ct.byref(o),ct.byref(p));self.assertEqual((o.value,p.value),(off,place),(clk,at,f))
    def test_the_window_opens_a_little_before_and_searches_after_a_silence(self):
        def widen(gone,place,off=5):
            o,p=ct.c_uint32(off),ct.c_uint32(place);self.assertEqual(self.c.h_widen(gone,ct.byref(o),ct.byref(p)),60);return o.value,p.value
        self.assertEqual([widen(0,300),widen(159,300),widen(0,4),widen(0,4,CLK)],[(5,291),(5,291),(6,620),(0,620)])
        for gone,far in ((160,8),(800,16),(3200,80)):
            seen={}
            for g in range(gone,gone+40*200 if gone==3200 else gone+100,2):
                if g//40//8==gone//40//8 or gone<3200:seen.setdefault(widen(g,300)[1]-291,0);seen[widen(g,300)[1]-291]+=1
            self.assertEqual({x%8 for x in seen},{0});self.assertLessEqual(max(map(abs,seen)),far+8);self.assertIn(8,seen);self.assertIn(-8,seen);self.assertIn(0,seen)
    def test_waits_without_a_caller(self):
        self.start();self.run_ms(3000);r=self.report()
        self.assertEqual((r['state'],r['calls'],r['errors'],r['resets'],r['late']),(SCAN,0,0,0,0))
        self.assertGreater(r['windows'],130);self.assertEqual(self.c.sim_early(),0)
    def test_the_prepared_memory(self):
        self.start();m=self.c.sim_mem;g=self.c.sim_reg
        self.assertEqual((m(0x100),m(0x11A),m(0x12A),m(0x162),m(0x116)),(5,0x8012,0x0104,0x2808,0x8013))
        self.assertEqual([m(0x11E+i) for i in range(0,10,2)],[0xFFFF]*4+[0x7FFF])
        self.assertEqual((m(0x240),m(0x2A2),m(0x2AC),m(0x114)>>6),(0x24E,0x240,0x3C00,18))
        self.assertEqual((g(0x2C),g(0x98),g(0xB0),g(0x1E0),g(0x00)&0x100),(0x240,0x0F5E,0x81D600E6,0x8028,0x100))
    def check_ten_seconds(self,**k):
        self.start(**k);self.run_ms(60);self.set(call=1);self.run_ms(10500);r=self.report()
        self.assertEqual((r['state'],r['links'],r['lost'],r['errors'],r['resets']),(LINK,1,0,0,0),(k,r))
        self.assertLess(r['gap_most'],3200 if k.get('delay',0)>1000 and k.get('every',1)>1 else 800,k)   # 500 ms, but for a seldom caller and very late interrupts
        self.assertGreater(r['poll'],0);self.assertGreater(r['lmp'],0)
        self.assertEqual((self.c.sim_early(),self.c.sim_wrong_clock()),(0,0));return r
    def test_the_first_messages_are_answered_in_order(self):
        self.addCleanup(self.c.sim_repeat,0)
        for every,repeat in ((1,0),(20,0),(1,1)):
            self.c.sim_repeat(repeat);self.start(every=every);self.run_ms(60);self.set(call=1);self.run_ms(3000);r=self.report()
            log=(ct.c_uint8*400)();n=self.c.sim_replies(log)
            replies=[bytes(log[20*i+1:20*i+1+log[20*i]]) for i in range(n)]
            self.assertEqual([(x[0]>>1,x[0]&1,len(x)) for x in replies],
                             [(38,0,6),(40,0,9),(127,0,12),(3,0,2),(49,1,1),(2,0,17),(4,0,3),(4,0,3)])
            self.assertEqual(replies[1][1:],bytes((0x14,0,0,0,0x18,0,0x18,0x80)))   # one slot, adaptive hopping, tells how it hears the channels
            self.assertEqual(replies[3][1],51);self.assertEqual(replies[5][1:],b'\0\x0bFrost Audio\0\0\0')
            self.assertEqual((replies[6][1:],replies[7][1:]),(bytes((19,0x1A)),bytes((11,6))))    # no role switch; no key
            self.assertEqual((r['put'],r['sent'],r['lmp'],r['repeats']),(8,8,8,8*repeat))
    def test_ten_seconds_at_every_phase(self):
        for phase in (0.0,1.0,67.0,68.0,69.0,300.0,556.0,557.0,612.0,624.0):
            for theirs in (777778,777779):self.check_ten_seconds(phase=phase,theirs=theirs)
    def test_ten_seconds_with_the_clocks_apart(self):
        for ppm in (-40.0,-20.0,20.0,40.0):
            for every in (1,20):self.check_ten_seconds(ppm=ppm,every=every)
    def test_a_caller_that_talks_seldom_is_heard_at_every_phase(self):
        for phase in range(0,1250,31):
            for ppm in (-40.0,40.0):
                for delay in (20.0,400.0,1300.0):self.check_ten_seconds(phase=float(phase),ppm=ppm,every=20,delay=delay)
    def test_the_clock_difference_is_the_callers(self):
        for phase in (0.0,300.0,560.0,624.0):
            r=self.check_ten_seconds(phase=phase);self.assertLessEqual(abs(r['offset']-self.c.sim_true_offset()),1)
    def test_the_first_poll_heard_only_after_some_turns(self):
        for turns in range(15):
            for phase in (0.0,300.0,560.0,624.0):
                self.start(phase=phase);self.run_ms(60);self.set(call=1);self.c.sim_first(turns);self.run_ms(3000);r=self.report()
                self.assertEqual((r['state'],r['links'],r['lost'],self.c.sim_wrong_clock()),(LINK,1,0,0),(turns,phase,r))
    def test_ten_seconds_over_the_clocks_wrap(self):
        self.check_ten_seconds(our=CLK-4000);self.check_ten_seconds(theirs=CLK-4001);self.check_ten_seconds(our=CLK-300,theirs=CLK-5000)
    def test_a_slow_interrupt_only_skips_windows(self):
        for delay in (5.0,400.0,1300.0,3000.0):self.check_ten_seconds(delay=delay)
    def test_hears_every_turn_with_a_normal_interrupt(self):
        for phase in range(0,625,48):
            r=self.check_ten_seconds(phase=float(phase));self.assertGreater(r['synced'],7700 if 9<phase<490 else 3900,phase)          # of 8000 turns; when it opens later in our slot, our answer reaches into the slot of the next window
    def test_a_busy_main_loop_is_no_matter(self):
        self.start();self.run_ms(60);self.set(call=1);self.run_ms(5000,64000.0);r=self.report()
        self.assertEqual((r['state'],r['resets']),(LINK,0))
    def test_a_silent_caller_is_dropped_and_the_next_one_taken(self):
        self.start();self.run_ms(60);self.set(call=1);self.run_ms(1000);self.set(silent=1);self.run_ms(1500)
        self.assertEqual(self.report()['state'],LINK)
        self.run_ms(1000);r=self.report();self.assertEqual((r['state'],r['lost'],r['errors']),(SCAN,1,0));self.assertGreater(r['link_ms'],2000)
        self.set(call=1);self.run_ms(500);r=self.report();self.assertEqual((r['state'],r['links']),(LINK,2))
    def test_a_caller_that_never_polls(self):
        self.start();self.run_ms(60);self.set(call=1,silent=1);self.run_ms(200);r=self.report()
        self.assertEqual((r['state'],r['fhs'],r['first'],r['first_none'],r['links']),(SCAN,1,1,1,0))
    def test_a_short_silence_is_survived(self):
        self.start(ppm=30.0);self.run_ms(60);self.set(call=1);self.run_ms(500);self.set(silent=1);self.run_ms(1500);self.set();self.run_ms(500)
        r=self.report();self.assertEqual((r['state'],r['links'],r['lost']),(LINK,1,0));self.assertGreater(r['gap_most'],2300)
    def test_a_wrong_fhs_goes_back_to_wait(self):
        self.start();self.run_ms(60);self.set(call=1,parity=1);self.run_ms(100);r=self.report()
        self.assertEqual((r['state'],r['fhs'],r['fhs_bad'],r['first']),(SCAN,0,1,0))
        self.set(call=1,corrupt=1);self.run_ms(100);r=self.report();self.assertEqual((r['fhs'],r['bad'],r['state']),(0,1,SCAN))
    def test_a_call_that_stops_half_way(self):
        self.start();self.run_ms(60);self.set(call=1,only=1);self.run_ms(30);self.set();self.run_ms(200);r=self.report()
        self.assertEqual((r['state'],r['unfinished'],r['resets']),(SCAN,1,0))
        self.set(call=1);self.run_ms(300);self.assertEqual(self.report()['state'],LINK)
    def test_an_error_restarts_the_core_and_five_more_give_up(self):
        self.start();self.run_ms(60);self.set(call=1);self.run_ms(300);self.set(fault=1);self.run_ms(50);r=self.report()
        self.assertEqual((r['state'],r['errors'],r['why'],r['where']&15),(SCAN,1,8,LINK))
        self.set(call=1);self.run_ms(300);self.assertEqual(self.report()['state'],LINK)
        for _ in range(5):self.set(fault=1);self.run_ms(50)
        r=self.report();self.assertEqual((r['state'],r['errors']),(GAVE_UP,6));self.assertEqual(self.c.sim_reg(0)&0x100,0)
    def test_windows_that_never_end(self):
        self.start();self.set(wedge=1);self.run_ms(150);r=self.report()
        self.assertGreater(r['resets'],0);self.assertEqual(r['why'],0xFFFFFFFF)
    def test_the_cipher_s_key_goes_where_the_radio_takes_it_and_never_out(self):
        key=bytes(range(0xA1,0xB1));place=lambda:b''.join(struct.pack('<H',self.c.sim_mem(0x12E+i)) for i in range(0,16,2))
        self.start();self.run_ms(60);self.c.sim_cipher(key);self.assertEqual(place(),bytes(16))              # no link yet
        self.set(call=1);self.run_ms(500);before=self.c.sim_mem(0x118);self.c.sim_cipher(key)
        self.assertEqual((place(),self.c.sim_mem(0x118)),(key,before|0x101))
        p=(ct.c_uint8*72)()
        for page in range(16):self.c.sim_report(p,page);self.assertNotIn(key[:4],bytes(p),page)
        for page in (3,4):self.c.sim_report(p,page);self.assertEqual(bytes(p[8:]),bytes(64))
        self.run_ms(100);self.assertEqual(self.report()['state'],LINK)
        for end in (lambda:self.c.sim_cipher(None),lambda:(self.c.sim_cipher(None),self.c.sim_stop()),lambda:(self.set(silent=1),self.run_ms(30000))):     # nor once its link is over
            self.start();self.run_ms(60);self.set(call=1);self.run_ms(500);self.c.sim_cipher(key);self.assertEqual(place(),key);end()
            for page in range(16):self.c.sim_report(p,page);self.assertNotIn(key[:4],bytes(p),page)
        self.start();self.run_ms(60);self.c.sim_report(p,3);self.assertNotEqual(bytes(p[8:]),bytes(64))      # a new start wipes it, and the page is back
    def test_a_long_silence_of_the_caller_is_counted_and_that_we_listened(self):
        self.start();self.run_ms(60);self.set(call=1);self.run_ms(1000);a=self.report();self.set(silent=1);self.run_ms(300);self.set();self.run_ms(500);r=self.report()
        d={k:r[k]-a[k] for k in r if k.startswith('quiet')};self.assertEqual((d['quiet64'],d['quiet128'],d['quiet256'],d['quiet512'],r['lost']),(0,0,1,0,0))
        self.assertAlmostEqual(d['quiet_slots'],480,delta=8);self.assertAlmostEqual(d['quiet_heard'],240,delta=8)
    def test_the_tool_reads_the_same_names(self):
        import bt_own;self.assertEqual(bt_own.NAMES,NAMES)
        self.start();self.run_ms(60);self.set(call=1);self.run_ms(3000)
        pages=[]
        for page in (0,1,2):
            p=(ct.c_uint8*72)();self.c.sim_report(p,page);pages.append(bytes(p))
        r=bt_own.parse(pages);self.assertEqual((r['state'],r['links'],r['lt_addr']),(LINK,1,5));self.assertGreater(r['linked_s'],2.5)
    def test_the_service_channel_opens_and_a_question_is_answered(self):
        sig=lambda code,ident,body:struct.pack('<HHBBH',4+len(body),1,code,ident,len(body))+body
        def frames():
            b=(ct.c_uint8*600)();n=self.c.sim_came(b);b=bytes(b[:n]);out=[];i=0
            while i<n:
                k=b[i]>>3;piece=b[i+1:i+1+k];i+=1+k
                if b[i-1-k]&3==2:out.append(piece)
                else:out[-1]+=piece
            return out
        def say(b):
            for i in range(0,len(b),17):self.c.sim_piece(1 if i else 2,b[i:i+17],len(b[i:i+17]))
            self.run_ms(400)
        self.addCleanup(self.c.sim_repeat,0)
        for repeat in (0,1):
            self.start();self.set(call=1);self.run_ms(900);self.c.sim_repeat(repeat)
            say(sig(2,0x78,struct.pack('<HH',1,0x40)))                                          # connect: SDP
            f=frames();self.assertEqual(f[0][4:6],bytes((3,0x78)));dcid,scid,res=struct.unpack('<HHH',f[0][8:14]);self.assertEqual((scid,res),(0x40,0))
            say(sig(4,0x79,struct.pack('<HH',dcid,0)))
            ours=next(x for x in frames() if x[4]==4)
            say(sig(5,ours[5],struct.pack('<HHH',dcid,0,0)))
            q=bytes((6,0,1,0,15,0x35,3,0x19,0x11,0x0B,0,100,0x35,5,0x0A,0,0,0xFF,0xFF,0))       # everything about the audio sink
            say(struct.pack('<HH',len(q),dcid)+q)
            answer=frames()[-1];self.assertEqual(struct.unpack('<HH',answer[:4]),(len(answer)-4,0x40));self.assertEqual(answer[4],7);self.assertIn(b'Frost Audio',b''.join(frames()[-1:]))
            import bt_own;p=(ct.c_uint8*72)();self.c.sim_report(p,9);d=bt_own.data(p)
            self.assertEqual((d['put']==d['sent'],d['got'],d['twice'],d['full']),(True,5,5*repeat,0))
            a,b=((ct.c_uint8*72)() for _ in range(2));self.c.sim_report(a,5);self.c.sim_report(b,6);e=bt_own.events(a,b)['events'];self.assertEqual((e.count('l2cap-up(0)'),e[-1]),(1,'channel-open(0)'));self.assertEqual(self.report()['errors'],0)
    def test_long_packets_one_after_the_other(self):
        for ours in (0,0x7FFF000):
            for delay in (20.0,120.0):
                self.start(ours,every=3,delay=delay);self.c.sim_big();self.set(call=1);self.run_ms(900)
                import bt_own;p=(ct.c_uint8*72)();self.c.sim_report(p,9);a=bt_own.data(p)['got'];self.run_ms(3000);self.c.sim_report(p,9);d=bt_own.data(p)
                self.assertGreater(d['got']-a,3000/3.75*.97);self.assertEqual(self.report()['errors'],0)          # one every six slots
                self.c.sim_report(p,8);w=struct.unpack('<32H',bytes(p)[8:]);self.assertTrue(all(v&1023 and v>>13==0 for v in w))
    def test_a_longer_or_moved_window_keeps_the_link(self):
        self.addCleanup(self.c.sim_shape,60,9)
        for half,early in ((60,9),(30,9),(200,9),(60,5),(60,13)):
            self.c.sim_shape(half,early)
            for phase in (0.0,5.0,300.0,620.0):
                self.start(phase=phase);self.set(call=1);self.run_ms(2000);r=self.report()
                self.assertEqual((r['state'],r['links'],r['lost'],r['errors']),(LINK,1,0,0),(half,early,phase))
                self.assertGreater(self.c.sim_heard(),600)          # every other turn at worst, near the edge of our slot
    def test_the_keys_kept_over_a_power_off(self):
        c=self.c;none=(ct.c_uint8*101)();c.h_keys_put(none);self.addCleanup(c.h_keys_put,none)
        def kept():p=(ct.c_uint8*101)();n=c.h_keys_get(p);return n,p
        n0,p=kept();self.assertEqual((bytes(p),c.h_keys_held()),(bytes(101),0))
        for n in (11,12,13,14,15):c.h_store(n)                     # the fifth takes the oldest one's place
        n1,p=kept();self.assertEqual(((n1-n0)&255,c.h_keys_held(),[c.h_find(n) for n in (11,12,13,14,15)]),(5,4,[0,12,13,14,15]))
        c.h_delete(13);self.assertEqual((kept()[0],c.h_find(13)),(n1,0))   # the caller's word alone is no change to keep
        c.h_keys_put(p);self.assertEqual([c.h_find(n) for n in (11,12,13,14,15)],[0,12,13,14,15]);self.assertEqual(bytes(kept()[1]),bytes(p))
        c.h_store(16);self.assertEqual([c.h_find(n) for n in (12,13,14,15,16)],[0,13,14,15,16])     # and the turn goes on after it
        self.start();self.assertEqual(c.h_keys_held(),4)            # the link's start leaves them
    def test_a_search_finds_it_only_while_pairing(self):
        self.power_on();self.gather(self.samples(1))
        self.start();self.c.sim_search(3);self.run_ms(500);self.assertEqual(self.report()['searched'],0)
        self.c.sim_pair();self.run_ms(500);r=self.report();self.assertEqual((r['searched'],r['errors'],r['state']),(3,0,SCAN))
        b=(ct.c_uint8*80)();n=self.c.sim_found(b);b=bytes(b);self.assertEqual((n,b[0],b[1]),(17,2,3))
        self.assertEqual(b[20:37],b'\x0c\x09Frost Audio\x03\x03\x0b\x11')
        v=int.from_bytes(b[2:20],'little');self.assertEqual((v>>34&0xFFFFFF,v>>58&1,v>>88&0xFFFFFF),(0x030201,1,0x240414))
        self.set(call=1);self.run_ms(900);self.assertEqual((self.report()['state'],self.report()['links']),(LINK,1))      # calls still get through
        self.start();self.c.sim_pair();self.run_ms(121000);n=self.report()['searched'];self.c.sim_search(3);self.run_ms(300);self.assertEqual(self.report()['searched'],n)
    NEED,STUCK=1024,160
    def power_on(self):
        self.c.h_power_on();self.addCleanup(self.c.h_power_on)
    def samples(self,seed,n=NEED+40):
        r=random.Random(seed);return [(480000+r.randrange(1<<16),r.randrange(1<<32)) for _ in range(n)]
    def gather(self,samples):
        for gap,v in samples:self.c.h_stir(gap,v)
    def draw(self,n=24):
        p=(ct.c_uint8*n)(*[0xA5]*n);return bytes(p) if self.c.h_random(p,n) else self.assertEqual(bytes(p),b'\xA5'*n)
    def count(self):return self.c.h_random_state()&0xFFFF
    def test_no_random_numbers_before_enough_samples(self):
        self.power_on();self.assertIsNone(self.draw())
        for gap,v in self.samples(2):
            before=self.count();self.assertIsNone(self.draw(16),before);self.c.h_stir(gap,v)
            if self.count()==self.NEED:break
        self.assertEqual((before,self.count(),self.c.h_random_state()>>24),(self.NEED-1,self.NEED,1));self.assertEqual(len(self.draw(16)),16)
    def test_random_numbers_never_come_twice(self):
        self.power_on();self.gather(self.samples(3));seen=set()
        for k in range(4000):seen.add(self.draw(16))                # nothing new gathered between them
        self.assertEqual(len(seen),4000)
        both=self.draw(80);self.assertEqual(len({both[i:i+16] for i in range(0,80,16)}),5)
        state=(ct.c_uint8*32)();last=self.draw(32);self.c.h_secret(state)
        self.assertNotEqual(hashlib.sha256(b'\2'+bytes(state)).digest(),last)                             # what is kept no longer gives the last one
    def test_other_samples_give_other_numbers(self):
        def after(samples):self.power_on();self.gather(samples);return self.draw(32)
        a=self.samples(4);first=after(a);self.assertEqual(after(a),first)                                  # they come from the samples alone,
        for at in (0,1,500,len(a)-1):
            for change in ((1,0),(0,1)):                                                                   # and from every one
                b=list(a);b[at]=(a[at][0]+change[0],a[at][1]^change[1]);self.assertNotEqual(after(b),first,(at,change))
        self.assertEqual(len({after(self.samples(k)) for k in range(100,150)}),50)
    def test_keys_and_address_change_the_numbers_but_do_not_count(self):
        none=(ct.c_uint8*101)();self.addCleanup(self.c.h_keys_put,none);a=self.samples(5);out=set()
        for k in (0,1,2):
            self.power_on();p=(ct.c_uint8*101)();p[1]=k>0;p[10]=k;self.c.h_keys_put(p);self.assertEqual(self.count(),0);self.gather(a);out.add(self.draw())
        self.assertEqual(len(out),3)
    def test_a_source_that_repeats_never_counts_as_enough(self):
        sources=dict(stopped=lambda k:0,even=lambda k:480000,line=lambda k:480000+3*k,one_step=lambda k:480000+(k&1))
        for n in (3,8,16):sources['every %d'%n]=lambda k,n=n:480000+(k%n)*(k%n)*7
        for name,gap in sources.items():
            self.power_on()
            for k in range(6000):self.c.h_stir(gap(k),k*0x9E3779B1&0xFFFFFFFF)
            self.assertLess(self.count(),32,name);self.assertGreater(self.c.h_random_state()>>16&255,30,name);self.assertIsNone(self.draw(),name)
    def test_a_source_that_stops_later_is_noticed_and_may_come_back(self):
        self.power_on();self.gather(self.samples(6));self.assertTrue(self.draw())
        self.gather([(480000,k) for k in range(self.STUCK-10)]);self.assertTrue(self.draw())
        self.gather([(480000,k) for k in range(20)]);self.assertIsNone(self.draw());self.assertEqual(self.c.h_random_state()>>16,1)
        self.gather(self.samples(7));self.assertTrue(self.draw())
    def test_pairing_waits_for_the_random_numbers(self):
        def told():
            import bt_own
            a,b=((ct.c_uint8*72)() for _ in range(2));self.c.sim_report(a,5);self.c.sim_report(b,6);e=bt_own.events(a,b);return e['pairing'],e['random']
        self.power_on();self.c.h_stir(0,0);self.start();self.c.sim_pair();self.c.sim_search(3);self.run_ms(125000)   # the counter stands still, longer than the two minutes
        pairing,noise=told();self.assertEqual((pairing,noise['ready'],self.report()['searched']),(0,0,0))
        self.power_on();self.run_ms(5000);pairing,noise=told();self.assertEqual((pairing,noise['ready']),(0,0));self.assertGreater(noise['count'],100)
        self.run_ms(40000);pairing,noise=told();self.assertEqual((pairing,noise),(1,dict(count=self.NEED,restarts=0,ready=1)));self.assertEqual(self.report()['searched'],3)
        self.run_ms(121000);self.assertEqual(told()[0],0)
    def test_the_grid_moves_over_our_slot_without_touching_the_next_turns(self):
        for ppm,phase in ((40.0,600.0),(40.0,612.0),(-40.0,30.0),(-40.0,15.0),(-20.0,12.0)):
            self.start(phase=phase,ppm=ppm);self.set(call=1);self.run_ms(3000);r=self.report()
            self.assertEqual((r['state'],r['errors'],r['lost'],self.c.sim_early()),(LINK,0,0,0),(ppm,phase))
    def test_a_late_interrupt_never_writes_the_turn_in_use(self):
        for delay in (60.0,1300.0,2600.0,3900.0,5200.0,7000.0):
            for big in (0,1):
                self.start(delay=delay)
                if big:self.c.sim_big()
                self.set(call=1);self.run_ms(4000);r=self.report()
                self.assertEqual((r['state'],r['errors'],self.c.sim_over()),(LINK,0,0),(delay,big))
    def test_counts_what_it_hears_on_each_channel(self):
        def pages():
            b=b''
            for page in range(10,16):
                p=(ct.c_uint8*72)();self.assertEqual(self.c.sim_report(p,page),72);b+=bytes(p)[8:]
            return struct.unpack('<160H',b[:320]),struct.unpack('<64b',b[320:])
        self.start();self.set(call=1);self.run_ms(500);n0,_=pages();r0=self.report();self.run_ms(500);n1,power=pages();r1=self.report()
        got=[(b-a)&0xFFFF for a,b in zip(n0,n1)]
        self.assertEqual([c for c in range(80) if got[2*c]],[0,26,52,78]);self.assertEqual(sum(got[1::2]),0)
        self.assertGreaterEqual(sum(got[0::2]),(r1['poll']+r1['null']-r0['poll']-r0['null'])//2)      # half of the simulated ones say a channel that is none
        self.assertEqual(power[0],-60)
    def test_tells_which_channels_it_hears_badly(self):
        m=(ct.c_uint8*10)()
        def places(ms):
            self.c.sim_classify(m,ct.c_uint32(ms));return [m[i//4]>>(i%4*2)&3 for i in range(40)]
        self.start();self.assertEqual(places(0),[0]*40)
        self.set(call=1);self.run_ms(500);p=places(1000)
        self.assertEqual({i:v for i,v in enumerate(p) if v},{0:1,13:1,26:1,39:1})     # the simulated channels 0, 26, 52 and 78
        self.set(call=1,corrupt=1);self.run_ms(500);p=places(2000)
        self.assertEqual({i:v for i,v in enumerate(p) if v},{0:3,13:3,26:3,39:3})
        self.assertEqual(places(61999)[13],3);self.assertEqual(places(62000)[13],0)   # after a minute it gets another try
    def test_a_bad_channel_rests_longer_each_time(self):
        m=(ct.c_uint8*10)()
        def place(ms):self.c.sim_classify(m,ct.c_uint32(ms));return m[3]>>2&3      # channels 26 and 27
        self.start();self.set(call=1);self.run_ms(500);place(0);self.set(call=1,corrupt=1);t=1000;rests=[]
        for k in range(6):
            self.run_ms(500);self.assertEqual(place(t),3);n=1
            while place(t+n*60000)==3:n+=1
            rests.append(n);t+=n*60000+1000
        self.assertEqual(rests,[1,2,4,8,16,16])
    def test_a_computer_can_read_every_page_and_change_nothing(self):
        """The questions 7E 5B .. of media_io.c, over USB or Bluetooth: the pages and BLE's counters. No other one is answered,
        and none reaches the radio, the link or the pairing."""
        import tempfile
        with tempfile.TemporaryDirectory() as d:
            shim=Path(d);(shim/'bt').mkdir()
            (shim/'usb_audio.h').write_text('#include <stdint.h>\n#define USB_AUDIO_IF_PLAY 1\n#define USB_AUDIO_IF_REC 2\n'
                'static inline void gp5_usb_audio_set_direct(int on){(void)on;}\nstatic inline int gp5_usb_audio_direct(void){return 0;}\n'
                'static inline int usb_audio_get_interface(int i){return i;}\nstatic uint32_t usb_audio_p_under,usb_audio_p_over,usb_audio_r_over;static int32_t usb_audio_ppm;\n')
            (shim/'bt/ble.h').write_text('#include <stdint.h>\nstruct media_query_ble{uint32_t state,last_reason,updates,events,missed,late,errors,rx_ok,rx_err,connects,'
                'disconnects,interval,tx_ok,tx_drop,port_drop,stalls,midi_rx,delta_n;int32_t delta_sum;};\nextern struct media_query_ble ble;\n')
            c=ct.CDLL(str(build(ROOT/('build/media_query'+('.dll' if os.name=='nt' else '.so')),ROOT/'tests/media_query_host.c',includes=(shim,ROOT/'firmware/controller'))))
        p=(ct.c_uint8*72)();self.start();answered=set()
        for n in range(3,15):
            for what in range(256):
                for k in range(256) if n>3 else (0,):
                    q=bytes((0x7E,0x5B,what,k)+(1,)*10)[:n]
                    if c.query(q,n,p):answered.add((n,what,k if n>3 else None));self.assertEqual(c.query_page(),k if what==0x0E else -1)
        self.assertEqual(c.query_changed(),0)
        pages=[k for k in range(256) if self.c.sim_report(p,k)==72];self.assertEqual(pages,list(range(16)))
        self.assertEqual(answered,{(4,0x0E,k) for k in pages}|{(4,0x11,k) for k in range(3)}|{(3,0x10,None)})
    def test_changes_channels_with_the_caller(self):
        """At the slot it says or a turn later, on and off, also with long packets, at every phase and over the clock's wrap."""
        for theirs in (0x1000,0x7FFFC00):
            for phase in (0.0,200.0,480.0,600.0):
                for big in (0,1):
                    self.start(0x100,theirs,phase)
                    if big:self.c.sim_big()
                    self.set(call=1);self.run_ms(900);before=self.c.sim_heard()
                    for fewer in (1,0,1):self.c.sim_hop(fewer,100);self.run_ms(300)
                    self.assertEqual(self.report()['state'],LINK);self.assertLessEqual(self.c.sim_deaf(),3,(theirs,phase,big));self.assertGreater(self.c.sim_heard()-before,150)
    def test_fixed_places_are_mapped_and_apart(self):
        """The processor sees the radio's 32 KB only at 0x80000000; anywhere else past 0x20048000 it stops (seen on the pedal)."""
        import re
        c=ROOT/'firmware/controller';used=0x2000+8*0x400                                        # the radio's: the last receive buffer's end
        text=''.join((c/n).read_text(encoding='utf-8') for n in('frost_btc.c','frost_btc_link.c','frost_btc_music.c'))
        self.assertEqual(re.findall('0x2004[89A-Fa-f][0-9A-Fa-f]{3}u',text),[])
        ring=int(re.search(r'bts_ring[\s\\]+\(\(uint32_t \*\)(0x\w+)u',text)[1],16)-0x80000000;l2=int(re.search(r'l2[\s\\]+\(\*\(frost_l2cap \*\)(0x\w+)u',text)[1],16)-0x80000000
        words=int(re.search(r'define PRING[\s\\]+(\d+)u',text)[1]);self.assertIn('RXDATA(n) (0x2000u + 0x400u * (n))',text);self.assertIn('define RXN 8u',text)
        self.assertLessEqual(used,ring);self.assertLessEqual(ring+4*words,l2);self.assertLessEqual(l2+0x2000,0x8000)
    def test_switched_off_in_the_middle_of_a_link_it_links_again(self):
        self.start();self.set(call=1);self.run_ms(503.3);self.assertEqual(self.report()['state'],LINK)
        self.c.sim_stop();self.run_ms(50);self.c.sim_again();self.set(call=1);self.run_ms(600)
        r=self.report();self.assertEqual((r['state'],r['skipped'],r['errors']),(LINK,0,0))
    def test_stop(self):
        self.start();self.run_ms(60);self.c.sim_stop();self.run_ms(50);r=self.report()
        self.assertEqual((r['state'],self.c.sim_reg(0)&0x100,self.c.sim_reg(0x0C)),(OFF,0,0));self.assertEqual([self.c.sim_mem(4*i) for i in range(16)],[0]*16)

if __name__=='__main__':
    unittest.main()
