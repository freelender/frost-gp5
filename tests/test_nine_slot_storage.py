"""Preset storage across chain lengths (docs/Build%20Firmware.md): the real controller and DSP code built
for six slots and for nine. The nine-slot build converts the presets of Frost 0.1 and 0.2 at its start. A record of the six-slot firmware converts to today's record alike in
the firmware, tools/frost_store.py and web/store.js, with slots 7..9 EMPTY."""
import ctypes as ct,json,os,shutil,struct,subprocess,sys,unittest,zlib
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'tools'),str(ROOT/'tests')]
from host import build
import frost_store as S
SCREAM,UK800,IR,DIGI,SPACE,GATE,HLPF=9,49,3,17,19,1,37
EMPTY=255;PST=0x54535046
def load(name,flags=()):
    c=ct.CDLL(str(build(ROOT/('build/%s%s'%(name,'.dll' if os.name=='nt' else '.so')),ROOT/'tests/slot_editor_host.c',includes=[ROOT/'tests/stubs'],flags=flags)))
    c.ge_host.argtypes=[ct.POINTER(ct.c_uint8),ct.c_uint,ct.POINTER(ct.c_uint8)];c.ge_store_name.restype=ct.c_char_p
    c.ge_files_get.argtypes=[ct.POINTER(ct.c_uint8)];c.ge_files_set.argtypes=[ct.POINTER(ct.c_uint8)]
    c.ge_preset_record.argtypes=[ct.c_uint,ct.POINTER(ct.c_uint8)];c.ge_actual_value.restype=ct.c_float
    return c
class NineSlotStorageTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.six=load('storage6',flags=['-DFROST_SLOT_COUNT=6u']);cls.nine=load('storage9',flags=['-DFROST_SLOT_COUNT=9u'])
    def settle(self,c,n=400):
        for _ in range(n):
            c.ge_pump(1);c.ge_tick_draw()
            if c.ge_ready():return
        self.fail('controller did not settle')
    def pump(self,c,n=400):
        for _ in range(n):c.ge_pump(1);c.ge_tick_draw()   # the main loop (fw_draw) runs the storage upgrade
    def host(self,c,q):
        a=(ct.c_uint8*len(q))(*q);o=(ct.c_uint8*100)();n=c.ge_host(a,len(q),o);return bytes(o[:n]) if n else None
    def chain(self,c,slots):
        return [c.ge_actual_type(i) for i in range(slots)],[c.ge_order(i) for i in range(slots)]
    def six_slot_flash(self):
        """Six-slot firmware: three named presets, one with CTL, and IR groups 0, 13, 14 and 20."""
        c=self.six;c.ge_init();self.settle(c);self.assertEqual(c.ge_slot_count(),6)
        for s,t in enumerate((GATE,SCREAM,UK800,IR,DIGI,SPACE)):self.assertEqual(c.ge_type_change(s,t),1);self.settle(c)
        c.ge_set_ctl_mask(0b100010)
        for i,name in ((0,b'FIRST'),(14,b'LAST OF FILE 0'),(59,b'NUMBER 60')):
            self.assertEqual(self.host(c,[0x7e,0x20,i,*name])[2],1);self.settle(c);self.pump(c,50)
            self.assertEqual(c.ge_store_name(i),name)
        for g in (0,13,14,20):self.assertEqual(c.ge_make_ir_group(g),1)
        for g in range(4):self.assertEqual(c.ge_file_exists(0,g),g==0 or g==3,g)   # pst-0 (0, 14) and pst-3 (59)
        size=c.ge_files_size();image=(ct.c_uint8*size)();c.ge_files_get(image);return image,self.chain(c,6)
    def files(self,image):
        """{name: [sector, ...]} of the intact files."""
        out={}
        for s in range(33):
            h=bytes(image[s*4096:s*4096+64])
            if struct.unpack_from('<I',h)[0]==0x46355047 and zlib.crc32(h[:56])==struct.unpack_from('<I',h,56)[0]:
                out.setdefault(h[24:56].split(b'\0')[0].decode(),[]).append(s)
        return out
    def add(self,image,firm,name,data):
        s=next(s for s in range(33) if all(b==255 for b in image[s*4096:s*4096+64]));h=bytearray(64)
        struct.pack_into('<IIIIIB',h,0,0x46355047,s+1,firm,len(data),zlib.crc32(data),1);h[24:24+len(name)]=name.encode()
        struct.pack_into('<I',h,56,zlib.crc32(bytes(h[:56])));h[60:]=b'\xff'*4;image[s*4096:s*4096+64+len(data)]=bytes(h)+data
    def old_record(self,i):
        """Preset i as Frost 0.2 stored it: a drive, CTL on it, cabinet i."""
        r=bytearray(364);r[:4]=bytes((0x46,0x50,2,9));r[4:12]=b'OLD %04d'%i;r[20]=9;r[30]=1
        for k in range(9):r[21+k]=8-k;r[32+36*k]=EMPTY
        r[32:36]=bytes((SCREAM,1,0,3));struct.pack_into('<3f',r,36,.6,.4,(i+1)/100);r[32+36:32+40]=bytes((IR,1,0,0))
        struct.pack_into('<2H',r,356,i,0xffff);return bytes(S._seal(r))
    def old_flash(self,extra=()):
        """Frost 0.2.1 with all 60 presets, and extra files."""
        image=(ct.c_uint8*(33*4096))(*b'\xff'*(33*4096))
        for g in range(6):self.add(image,PST,'psn-%d'%g,b''.join(self.old_record(g*11+k) if g*11+k<60 else bytes(364) for k in range(11)))
        for f in extra:self.add(image,*f)
        return image
    def start(self,image,n=1500):
        c=self.nine;c.ge_flash_cut(0,0);c.ge_init();c.ge_files_set(image);c.ge_reboot();self.pump(c,n);return c
    def after(self,c):
        image=(ct.c_uint8*c.ge_files_size())();c.ge_files_get(image);return image
    def record(self,c,i):
        b=(ct.c_uint8*512)();return bytes(b[:c.ge_preset_record(i,b)])
    def test_presets_of_frost_0_1_are_converted_at_the_start(self):
        image,chain6=self.six_slot_flash();old={}
        for i in (0,14,59):b=(ct.c_uint8*512)();old[i]=bytes(b[:self.six.ge_preset_record(i,b)])
        c=self.start(image);self.settle(c)
        for i in range(60):self.assertEqual(self.record(c,i),S.convert_preset(old[i],9,10) if i in old else b'',i)
        self.assertFalse(any(c.ge_file_exists(0,g) for g in range(4)))
        self.assertEqual([c.ge_file_exists(1,g) for g in (0,13,14,20)],[1,1,1,1])   # there was room: no cabinet goes
        self.assertEqual(c.ge_flash_load(14),1);self.pump(c,600);self.settle(c)
        self.assertEqual([c.ge_actual_type(i) for i in range(9)],chain6[0]+[EMPTY]*3)
        self.assertEqual(self.host(c,[0x7e,0x20,30,*b'NINE'])[2],1);self.settle(c);self.pump(c,200)
        self.assertEqual(c.ge_store_name(30),b'NINE')
        kept=self.after(c);c=self.start(kept);self.assertEqual(bytes(self.after(c)),bytes(kept))      # nothing left to do
    def test_presets_of_frost_0_2_are_converted_at_the_start(self):
        c=self.start(self.old_flash())
        for i in range(60):self.assertEqual(self.record(c,i),S.convert_preset(self.old_record(i),9,10),i)
        self.assertEqual(sorted(self.files(self.after(c))),['psx-%d'%g for g in range(7)])
    def test_presets_put_there_since_stay(self):
        """Frost 0.4.0 showed old presets as empty places: what the website wrote there is newer."""
        mine=bytearray(S.convert_preset(self.old_record(3),9,10));mine[4:12]=b'IMPORTED';mine=bytes(S._seal(mine))
        c=self.start(self.old_flash([(PST,'psx-0',bytes(436*3)+mine+bytes(436*5))]))
        for i in range(60):self.assertEqual(self.record(c,i),mine if i==3 else S.convert_preset(self.old_record(i),9,10),i)
        self.assertEqual(sorted(self.files(self.after(c))),['psx-%d'%g for g in range(7)])
    def test_a_full_storage_drops_only_cabinets_without_a_place(self):
        extra=[(0x42524946,'ir-%02d'%g,bytes([g+1])*3144) for g in range(21)]+[(0x4d434646,'amp-%d'%g,bytes([g+1])*4000) for g in range(6)]
        image=self.old_flash(extra);self.assertEqual(sum(map(len,self.files(image).values())),33)
        c=self.start(image,2500)
        for i in range(60):self.assertEqual(self.record(c,i),S.convert_preset(self.old_record(i),9,10),i)
        left=self.files(self.after(c));self.assertTrue({'ir-%02d'%g for g in range(14)}|{'amp-%d'%g for g in range(6)}<=set(left))
        # no such cabinet: the old presets stay for a start with room, and nothing hangs
        full=self.old_flash(extra[:14]+extra[21:]+[(0x4d434646,'more-%d'%g,bytes(4000)) for g in range(7)])
        c=self.start(full);self.settle(c);self.assertEqual(bytes(self.after(c)),bytes(full))
    def test_a_file_that_does_not_read_is_left_and_saving_works(self):
        image=self.old_flash();image[self.files(image)['psn-2'][0]*4096+100]^=1
        c=self.start(image);self.assertIn('psn-2',self.files(self.after(c)))
        for i in range(60):self.assertEqual(self.record(c,i),b'' if 22<=i<33 else S.convert_preset(self.old_record(i),9,10),i)
        self.settle(c);self.assertEqual(self.host(c,[0x7e,0x20,25,*b'NEW'])[2],1);self.settle(c);self.pump(c,200)
        self.assertEqual(c.ge_store_name(25),b'NEW')
    def test_a_power_cut_during_the_conversion_loses_nothing(self):
        image=self.old_flash();want=[S.convert_preset(self.old_record(i),9,10) for i in range(60)]
        c=self.start(image);total=c.ge_flash_ops();self.assertGreater(total,100)
        for cut in range(1,total+1,3):
            c.ge_init();c.ge_files_set(image);c.ge_flash_cut(cut,(cut*37)%300);c.ge_reboot();self.pump(c,150)
            c=self.start(self.after(c),250)
            self.assertEqual([i for i in range(60) if self.record(c,i)!=want[i]],[],cut)
            self.assertFalse([n for n in self.files(self.after(c)) if n.startswith('psn')],cut)
    def test_firmware_python_and_website_convert_presets_alike(self):
        """The firmware's own conversion, tools/frost_store.py and web/store.js turn the same
        six-slot record into the same nine-slot record, and back again."""
        image,_=self.six_slot_flash();six=self.six;old=[]
        for i in (0,14,59):b=(ct.c_uint8*512)();n=six.ge_preset_record(i,b);old.append(bytes(b[:n]))
        c=self.nine;new=[]
        for a in old:b=(ct.c_uint8*512)();self.assertEqual(c.ge_convert_record((ct.c_uint8*len(a))(*a),b),1);new.append(bytes(b[:436]))
        for a,b in zip(old,new):
            self.assertEqual((len(a),len(b)),(264,436))
            v3=S.convert_preset(a,9,10);self.assertEqual(S.convert_preset(v3,6),a)          # the tools write version 3
            v4=bytearray(v3);v4[2]=4;self.assertEqual(S._seal(v4),b)                       # the pedal saves the same as version 4
            r=(ct.c_uint8*512)();self.assertEqual(c.ge_convert_record((ct.c_uint8*436)(*v3),r),1);self.assertEqual(bytes(r[:436]),b)
        new=[S.convert_preset(a,9,10) for a in old]
        busy=bytearray(new[0]);busy[32+44*7]=GATE;busy=S._seal(busy)                   # block 8 in use
        with self.assertRaises(ValueError):S.convert_preset(busy,6)
        node=shutil.which('node')
        if not node:self.skipTest('Node.js not installed: website half not checked')
        jobs=[[a.hex(),9,10] for a in old]+[[b.hex(),6] for b in new]+[[busy.hex(),6]]
        out=json.loads(subprocess.run([node,str(ROOT/'tests/js/preset_convert.mjs'),json.dumps(jobs)],capture_output=True,text=True,check=True).stdout)
        self.assertEqual(out[:3],[b.hex() for b in new]);self.assertEqual(out[3:6],[a.hex() for a in old])
        self.assertTrue(out[6].startswith('error: '))
    def test_merged_blocks_keep_their_sound(self):
        """Presets saved before GAIN+BOOST and HPF+LPF were merged: the stored float32 values carry over
        (a linear GAIN as dB), and today's records load unchanged."""
        c=self.nine;c.ge_init();c.ge_record_words.argtypes=[ct.POINTER(ct.c_uint8),ct.POINTER(ct.c_uint32)]
        def load_block(kind,values,version=3):
            stride=44 if version==3 else 36;rec=bytearray(40+stride*9);rec[:4]=bytes((0x46,0x50,version,9));rec[20]=9
            for i in range(9):rec[21+i]=i;rec[32+stride*i]=EMPTY
            rec[32:36]=bytes((kind,1,0,len(values)));struct.pack_into('<%df'%len(values),rec,36,*values)
            w=(ct.c_uint32*400)();self.assertEqual(c.ge_record_words((ct.c_uint8*len(rec))(*rec),w),1)
            f=lambda k:struct.unpack('<f',struct.pack('<I',w[k]))[0]
            return w[3],[f(3+9*4+j) for j in range(3)]+[f(5+9*4+27+j) for j in range(3)]
        for version in (2,3):
            for kind,old,want,new in (
                    (0,[1.],0,[0.,0.]),(0,[2.],0,[6.0206,0.]),(0,[.5],0,[-6.0206,0.]),(0,[4.],0,[12.0412,0.]),(0,[0.],0,[-24.,0.]),
                    (0,[-3.5,1.],0,[-3.5,1.]),(57,[9.5,1.],0,[9.5,1.]),
                    (37,[120.,.9,1.],37,[120.,.9,18000.,.71,1.,1.]),(38,[5000.,1.2,1.],37,[20.,.71,5000.,1.2,0.,1.]),
                    (37,[90.,.8,7000.,1.1,1.,0.],37,[90.,.8,7000.,1.1,1.,0.])):
                got,values=load_block(kind,old,version);self.assertEqual(got,want,(version,kind,old))
                for a,b in zip(values,new):self.assertAlmostEqual(a,b,places=2,msg=str((version,kind,old,values)))
    def test_fresh_nine_slot_pedal_has_no_legacy_files(self):
        c=self.nine;c.ge_init();self.pump(c,600);self.settle(c)
        self.assertEqual([c.ge_file_exists(0,g) for g in range(4)],[0,0,0,0])
        self.assertEqual(self.host(c,[0x7e,0x20,5,*b'FIVE'])[2],1);self.settle(c);self.pump(c,50)
        self.assertEqual(c.ge_store_name(5),b'FIVE');self.assertTrue(c.ge_file_exists(0,200))
        # a save that uses a slot past six survives a restart
        self.assertEqual(c.ge_type_change(8,HLPF),1);self.settle(c)
        self.assertEqual(self.host(c,[0x7e,0x20,30,*b'NINE'])[2],1);self.settle(c);self.pump(c,50)
        c.ge_reboot();self.pump(c,600);self.settle(c)
        self.assertEqual((c.ge_store_name(30),c.ge_store_name(5)),(b'NINE',b'FIVE'))
        self.assertEqual(c.ge_flash_load(5),1);self.pump(c,600);self.settle(c);self.assertNotEqual(c.ge_actual_type(8),HLPF)
        self.assertEqual(c.ge_flash_load(30),1);self.pump(c,600);self.settle(c);self.assertEqual(c.ge_actual_type(8),HLPF)
if __name__=='__main__':unittest.main()
