"""Execute compiled detached ARM extension with controlled stubs for the
unchanged Frost output/loader handlers. No physical hardware or device writes."""
import argparse,sys,struct,json,hashlib
from pathlib import Path
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_THUMB,UC_MODE_MCLASS,UC_HOOK_CODE,UC_HOOK_MEM_WRITE
from unicorn.arm_const import *
from audit_gp5_layout import Elf
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument("--elf",type=Path,required=True,help="extension ELF from build_analog_experiment.py --audit-dir")
parser.add_argument("--profile", choices=("legacy", "eq-v3"), default="legacy")
args=parser.parse_args()
if not __debug__:
    raise ValueError("The verification requires assertions enabled")
e=Elf(args.elf)
if args.profile == "eq-v3":
    from build_analog_eq_experiment import EXT_SHA, EXT_ADDRESS
    original_output, original_command = 0x5088, 0x7c98
    original_quiet, original_flash = 0x6ca0, 0x6d54
else:
    from build_analog_experiment import EXT_SHA, EXT_ADDRESS
    original_output, original_command = 0x507c, 0x7d0c
    original_quiet, original_flash = 0x6d14, 0x6dc8
section=next(s for s in e.sections if s[3]==EXT_ADDRESS)
if hashlib.sha256(e.section_data(section)).hexdigest()!=EXT_SHA:
    raise ValueError("Not the pinned experimental extension")

func={s['name']:s['address'] for s in e.functions}
g=0x40011000;dma=0x40030000;reserve=0x10018e84;chain=0x10018274;tuner=0x20005044;line=0x20001938;mode=0x20001930
irl=0x1001e800+2*1128; rec=0x1001fe00;ret=0x3000
u=Uc(UC_ARCH_ARM,UC_MODE_THUMB|UC_MODE_MCLASS)
for a,n in [(0x3000,0x5000),(EXT_ADDRESS & ~0xfff,0x2000),(0x10018000,0x8000),(0x20000000,0x8000),(g,0x1000),(dma,0x1000)]:
 u.mem_map(a,n)
for s in e.sections:
 if s[3]==EXT_ADDRESS: u.mem_write(s[3],e.section_data(s))
def w(a,v):u.mem_write(a,struct.pack('<I',v))
def r(a):return struct.unpack('<I',u.mem_read(a,4))[0]
calls=[];writes=[];replies=[]
def hook(uc,a,size,_):
 if a==ret:uc.emu_stop();return
 if a==original_output:
  req=r(uc.reg_read(UC_ARM_REG_SP));calls.append(('output',req))
  if req>65536:w(line+4,1)
  gain=r(line)
  if r(line+4):gain=0
  elif gain<req:gain=min(req,gain+256)
  else:gain=max(req,gain-256)
  w(line,gain)
  for i in range(64):w(rec+i*4,0x1234)
  uc.reg_write(UC_ARM_REG_PC,uc.reg_read(UC_ARM_REG_LR))
 elif a==0x20000e00:
  ptr=uc.reg_read(UC_ARM_REG_R0);n=uc.reg_read(UC_ARM_REG_R1);replies.append(bytes(u.mem_read(ptr,n)))
  uc.reg_write(UC_ARM_REG_PC,uc.reg_read(UC_ARM_REG_LR))
 elif a==original_command:
  calls.append(('original',uc.reg_read(UC_ARM_REG_R0)));uc.reg_write(UC_ARM_REG_R0,23)
  uc.reg_write(UC_ARM_REG_PC,uc.reg_read(UC_ARM_REG_LR))
 elif a in (original_quiet,original_flash):
  calls.append(('loader',a))
  uc.reg_write(UC_ARM_REG_PC,uc.reg_read(UC_ARM_REG_LR))
def mem(uc,access,a,size,val,_):
 if g<=a<g+0x1000:
  assert size==4 and a in (g+0x24,g+8,g+0xc,g+0x10),(hex(a),size)
  writes.append((a,val))
u.hook_add(UC_HOOK_CODE,hook);u.hook_add(UC_HOOK_MEM_WRITE,mem)
def run(name,x=0,n=0):
 sp=0x20007000
 u.reg_write(UC_ARM_REG_SP,sp);u.reg_write(UC_ARM_REG_LR,ret|1)
 if name=='frost_ana_render':
  for reg,a in [(UC_ARM_REG_R0,0x20006000),(UC_ARM_REG_R1,0x20006100),(UC_ARM_REG_R2,0x20006200),(UC_ARM_REG_R3,0x20006300)]:u.reg_write(reg,a)
  w(sp,x)
 else:u.reg_write(UC_ARM_REG_R0,x);u.reg_write(UC_ARM_REG_R1,n)
 u.emu_start(func[name]|1,ret,count=20000)
 assert u.reg_read(UC_ARM_REG_PC)==ret,hex(u.reg_read(UC_ARM_REG_PC))
def frame(x=4096):run('frost_ana_render',x)
def dispatch(pref,token=42,version=1,reserved=0):
    p=struct.pack('<7I',0x001c7f54,version,token,1,pref,reserved,0)
    u.mem_write(0x20006c04,p);run('frost_ana_dispatch',0x7f54,len(p))
    return struct.unpack('<8I',replies[-1])
w(g+0x24,0xff123456);w(g+8,0xa0000001);w(irl+20,1)
frame(0)
assert writes==[(g+0x24,0xf8123456),(g+8,0xe0000001),(g+0xc,0x40000000)],writes
assert r(reserve+12)==1 and r(reserve)==0 and r(reserve+16)==0
# Original commands pass through exact ABI, no routing side effects.
run('frost_ana_dispatch',0x7f4a,28);assert calls[-1]==('original',0x7f4a) and u.reg_read(UC_ARM_REG_R0)==23
# Default DSP even with CC0 set, and malformed requests do not opt in.
w(mode,2)
for _ in range(60):frame()
assert r(reserve)==0 and len(writes)==3 and r(line)==4096
assert dispatch(1,token=0)[3]!=0 and r(reserve+16)==0
assert dispatch(1,version=2)[3]!=0 and r(reserve+16)==0
assert dispatch(1,reserved=1)[3]!=0 and r(reserve+16)==0
assert dispatch(2)[3]!=0 and r(reserve+16)==0
# Selecting TRUE while bypass already on is blocked until fresh CC0 press.
assert dispatch(1)[3:6]==(0,1,0)
for _ in range(60):frame()
assert r(reserve)==0 and r(reserve+8)==1
w(mode,0);frame();w(mode,2)
for _ in range(16):frame()
assert r(line)==0 and r(reserve)==1 and len(writes)==3
for _ in range(15):frame()
assert r(reserve)==2 and writes[-1]==(g+0x10,0x40000000)
assert dispatch(1)[3:6]==(0,1,1)
assert r(rec)==0
# Selecting DIGITAL while engaged switches the physical request back now.
assert dispatch(0)[3:6]==(0,0,0)
assert r(reserve)==3 and writes[-1]==(g+0xc,0x40000000)
for _ in range(40):frame()
assert r(reserve)==0 and r(line)==4096
# Mono/incompatible gating, fresh request, tuner lockout.
w(mode,0);frame();assert dispatch(1)[3:6]==(0,1,0)
w(mode,3)
for _ in range(40):frame()
assert r(reserve)==0 and r(reserve+8)==1
w(mode,0);frame();w(mode,2)
for _ in range(40):frame()
assert r(reserve)==2 and dispatch(1)[5]==1
w(tuner+20,1);frame()
assert r(reserve)==3 and writes[-1]==(g+0xc,0x40000000)
w(tuner+20,0)
for _ in range(40):frame()
assert r(reserve)==0 and r(reserve+8)==1
w(mode,0);frame();w(mode,2)
for _ in range(40):frame()
assert r(reserve)==2
# Poll lease expiry drops back to processed route and blocks stale re-entry.
for _ in range(1300):frame()
assert r(reserve)==0 and r(reserve+8)==1 and writes[-1]==(g+0xc,0x40000000)
assert dispatch(1)[5]==0
for _ in range(40):frame()
assert r(reserve)==0
w(mode,0);frame();w(mode,2)
for _ in range(40):frame()
assert r(reserve)==2
w(irl+28,1);run('frost_ana_spi_quiet')
assert r(reserve)==3 and writes[-1]==(g+0xc,0x40000000) and calls[-1]==('loader',original_quiet)
out=dict(compiled_arm_extension='passed',frames=sum(k=='output' for k,v in calls),
         preference_requests=len(replies),gpio_writes=[(hex(a),hex(v)) for a,v in writes],
         limit='Controlled original handler/transport stubs; no real DAC or physical hardware')
print(json.dumps(out,indent=2))
