"""ARM emulator cost of every effect type, alone in a one-slot chain: working tree vs a Git revision.

Builds the whole DSP chain twice with the firmware's flags and defines (tools/chain_arm_bench.c), binds each overlay
module as the planner would, and runs settled 64-sample guarded blocks in the Unicorn Cortex-M4 emulator. A type's
cost is its blocks over the empty chain's. Prints, for each type, the estimated cycles a block before and after, and
whether the output is the same bit for bit (else the error's level under the signal, in dB), plus the size of every
overlay module that changed (what a chain takes of the overlay pool, firmware.h FROST_OVL_POOL).

Cycle estimate: one per instruction, plus 13 for each VDIV/VSQRT (14 on the M4) and 2 for each fused multiply-add
(VFMA/VFMS/VFNMA/VFNMS/VMLA/VMLS: 3 on the M4). Flash wait states, bus contention and stalls are not modelled:
EMULATOR NUMBERS, NOT pedal cycles (the pedal's are about 2.5 to 3.5 times these). NAM and IR (types 3, 33) need
their files and 38, 57 never reach the DSP: they are skipped.

  <emu python> tools/chain_arm_bench.py --toolchain <dir with arm-none-eabi-gcc> [--base REV] [--types 9,13,49]
      [--params 50,50,50] [--input 0..4] [--presets] [--json out.json]

--input 4 plays a plucked guitar phrase (a strummed E chord, then a single B3 pluck just before the measured blocks)
instead of white noise: drives then see the small sample-to-sample steps of a real string. --presets runs every
factory preset's whole chain (presets/factory.json, knobs as stored; IR and NAM slots left out) instead of one type
at a time.

Needs the unicorn and pyelftools Python packages. Never accesses hardware.
"""
import argparse,json,math,re,struct,sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
import pitch_arm_bench as pab
SKIP=(3,33,38,57)
def ovl_lists(src):
    """FROST_OVL_MODULES and FROST_OVL_BLOCKS of a tree's firmware.h, as a header for the bench."""
    text=(src/'firmware/dsp/firmware.h').read_text(encoding='utf-8')
    out=[]
    for name in ('FROST_OVL_MODULES','FROST_OVL_BLOCKS'):
        m=re.search(r'#define '+name+r'\((\w)\)(?:[^\n]*\\\n)*[^\n]*',text)
        if not m:raise SystemExit(name+' not found in '+str(src/'firmware/dsp/firmware.h'))
        out.append(m.group(0))
    return '\n'.join(out)+'\n'
def compile_tree(tc,src,out):
    out.mkdir(parents=True,exist_ok=True);(out/'bench.ld').write_text(pab.LD)
    (out/'chain_arm_bench_ovl.h').write_text(ovl_lists(src))
    bench=pab.wsl_path(ROOT/'tools/chain_arm_bench.c');f=pab.FLAGS+['-I'+pab.wsl_path(src),'-I'+pab.wsl_path(out)]
    pab.tool(tc,'arm-none-eabi-gcc',f+['-c',bench,'-o',pab.wsl_path(out/'bench.o')])
    pab.tool(tc,'arm-none-eabi-gcc',f+['-T',pab.wsl_path(out/'bench.ld'),bench,'-lgcc','-o',pab.wsl_path(out/'bench.elf')])
    sizes={}
    for line in pab.tool(tc,'arm-none-eabi-objdump',['-h',pab.wsl_path(out/'bench.o')]).splitlines():
        w=line.split()
        if len(w)>3 and w[1].startswith('.ovl.'):m=w[1].split('.')[2];sizes[m]=sizes.get(m,0)+int(w[2],16)
    return out/'bench.elf',sizes
class Emu:
    """Unicorn Cortex-M4 with the bench ELF; counts instructions, VDIV/VSQRT and fused multiply-adds of the measured
    calls only (the hook is attached for those, so warm-up blocks run at full speed)."""
    def __init__(s,path):
        import unicorn
        from unicorn import arm_const as arm
        from elftools.elf.elffile import ELFFile
        s.uc,s.arm=unicorn,arm
        u=unicorn.Uc(unicorn.UC_ARCH_ARM,unicorn.UC_MODE_THUMB|unicorn.UC_MODE_MCLASS);u.ctl_set_cpu_model(arm.UC_CPU_ARM_CORTEX_M4)
        u.mem_map(0x10000000,0x400000);u.mem_map(0x20000000,0x100000);u.mem_map(0xe0000000,0x100000);u.mem_map(0x01000000,0x1000)
        with open(path,'rb') as f:
            e=ELFFile(f);s.sym={x.name:x['st_value'] for x in e.get_section_by_name('.symtab').iter_symbols()}
            for seg in e.iter_segments():
                if seg['p_type']=='PT_LOAD' and seg['p_filesz']:u.mem_write(seg['p_paddr'],seg.data())
        u.mem_write(0x01000000,b'\x00\xbe');u.mem_write(0xe000ed88,struct.pack('<I',0xf<<20))
        s.u=u;s.hook=None;s.kind={};s.n=s.d=s.f=0
    def _count(s,uc,a,size,ud):
        s.n+=1;k=s.kind.get(a)
        if k is None:
            k=0
            if size==4:
                h,l=struct.unpack('<HH',uc.mem_read(a,4))
                if ((h&0xffb0)==0xee80 and (l&0x0f50)==0x0a00) or ((h&0xffbf)==0xeeb1 and (l&0x0fd0)==0x0ac0):k=1   # VDIV, VSQRT
                elif (h&0xffb0) in (0xeea0,0xee90,0xee00,0xee10) and (l&0x0f10)==0x0a00:k=2   # VFMA/VFMS, VFNMA/VFNMS, VMLA/VMLS, VNMLA/VNMLS
            s.kind[a]=k
        if k==1:s.d+=1
        elif k==2:s.f+=1
    def call(s,name,*args,count=False):
        """Run a bench function; with count, return its estimated cycles."""
        if count!=(s.hook is not None):
            if count:s.hook=s.u.hook_add(s.uc.UC_HOOK_CODE,s._count)
            else:s.u.hook_del(s.hook);s.hook=None
            s.u.ctl_flush_tb()   # code translated without (or with) the hook keeps it otherwise
        for i,v in enumerate(args):s.u.reg_write((s.arm.UC_ARM_REG_R0,s.arm.UC_ARM_REG_R1,s.arm.UC_ARM_REG_R2,s.arm.UC_ARM_REG_R3)[i],v)
        s.u.reg_write(s.arm.UC_ARM_REG_SP,0x20080000);s.u.reg_write(s.arm.UC_ARM_REG_LR,0x01000001)
        s.n=s.d=s.f=0;s.u.emu_start(s.sym[name]|1,0x01000000)
        return s.n+13*s.d+2*s.f
    def w32(s,name,v):s.u.mem_write(s.sym[name],struct.pack('<I',v))
def phrase(n):
    """Karplus-Strong guitar phrase, deterministic: E2 B2 E3 G#3 strummed 12 ms apart at 0, B3 at 290 blocks."""
    x=[0.0]*n;seed=[22222]
    def rnd():
        seed[0]=(seed[0]*1664525+1013904223)&0xffffffff;return ((seed[0]>>8)/8388608.0)-1.0
    def pluck(start,f0,amp):
        L=max(2,int(48000.0/f0+0.5));line=[];lp=0.0
        for i in range(L):lp+=0.5*(amp*rnd()-lp);line.append(lp)
        k=0;prev=0.0
        for i in range(start,n):
            v=line[k];line[k]=0.998*0.5*(v+prev);prev=v;x[i]+=v;k=k+1 if k+1<L else 0
    for j,f in enumerate((82.41,123.47,164.81,207.65)):pluck(576*j,f,0.3)
    pluck(290*64,246.94,0.4)
    return x
PHRASE=None
def run(e,t,params,mode,warm=300,blocks=32,chain=None):
    """Mean estimated cycles of settled blocks and the output samples, or None if the chain refuses the type."""
    e.u.mem_write(e.sym['bench_p'],struct.pack('<16f',*(list(params)+[0.]*16)[:16]));e.w32('bench_np',len(params))
    e.w32('bench_amp_mode',mode if mode<4 else 0);e.w32('bench_rng',12345)
    if chain is None:e.call('bench_setup',t)
    else:
        for i,(ty,kn) in enumerate(chain):
            e.u.mem_write(e.sym['bench_types']+4*i,struct.pack('<I',ty));e.u.mem_write(e.sym['bench_cnp']+4*i,struct.pack('<I',len(kn)))
            e.u.mem_write(e.sym['bench_cp']+64*i,struct.pack('<16f',*(list(kn)+[0.]*16)[:16]))
        e.call('bench_setup_chain',len(chain))
    if not struct.unpack('<i',e.u.mem_read(e.sym['bench_ok'],4))[0]:return None
    global PHRASE
    if mode==4 and (PHRASE is None or len(PHRASE)<64*(warm+blocks)):PHRASE=struct.pack('<%df'%(64*(warm+blocks)),*phrase(64*(warm+blocks)))
    out=bytearray();c=[]
    for b in range(warm+blocks):
        if mode==4:e.u.mem_write(e.sym['bench_in'],PHRASE[256*b:256*b+256]);e.w32('bench_blocks',b+1)
        else:e.call('bench_fill',1)
        if b<warm:e.call('bench_block')
        else:c.append(e.call('bench_block',count=True))
        out+=e.u.mem_read(e.sym['bench_out'],256)
    return sum(c)/len(c),bytes(out)
def names():
    t=(ROOT/'engine/metadata.h').read_text(encoding='utf-8');i=re.search(r'enum\s*\{(?=\s*FROST_GAIN\b)',t).end();j=t.index('FROST_EFFECTS,',i)
    out=[];v=0
    for k in (x.strip() for x in re.sub(r'/\*.*?\*/','',t[i:j],flags=re.S).split(',')):
        if not k:continue
        if '=' in k:k,val=(x.strip() for x in k.split('='));v=int(val)
        out.append((v,k[6:]));v+=1
    return out
def compare(t,n,rb,rw,empty):
    cb,cw=rb[0]-empty['base'],rw[0]-empty['work']
    fa=struct.unpack('<%df'%(len(rb[1])//4),rb[1]);fb=struct.unpack('<%df'%(len(rw[1])//4),rw[1])
    es=sum(x*x for x in fa);ed=sum((x-y)**2 for x,y in zip(fa,fb))
    snr=None if not ed else 10*math.log10(es/ed) if es else 0.0
    print('%3d %-16s %8.0f -> %8.0f  (%+6.1f%%)  %s'%(t,n,cb,cw,100.0*(cw/cb-1.0) if cb else 0.0,'bit for bit' if not ed else 'error %.0f dB under the signal'%snr),flush=True)
    return dict(type=t,name=n,before=round(cb),after=round(cw),identical=not ed,snr_db=snr)
def factory_chains():
    """(name, [(type, knobs)]) of every factory preset, knobs in effects.json order divided by their scale; IR and NAM
    slots (types 3 and 33: they need files) left out."""
    meta=json.loads((ROOT/'web/effects.json').read_text(encoding='utf-8'))['effects']
    out=[]
    for p in json.loads((ROOT/'presets/factory.json').read_text(encoding='utf-8'))['presets']:
        chain=[]
        for b in p['chain']:
            if b['type'] in SKIP:continue
            ps=meta[str(b['type'])]['params']
            chain.append((b['type'],[float(b['params'].get(q['name'],q['initial']))/q.get('scale',1) for q in ps]))
        out.append(('%02d %s'%(p['number'],p['name'][:12]),chain))
    return out
def main():
    a=argparse.ArgumentParser(description=__doc__,formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument('--toolchain',required=True);a.add_argument('--base',default='HEAD');a.add_argument('--types',default='')
    a.add_argument('--params',default='');a.add_argument('--input',type=int,default=0,choices=range(5));a.add_argument('--json');a.add_argument('--presets',action='store_true')
    o=a.parse_args()
    from pitch_harness import export_tree
    base=export_tree(o.base,ROOT/'build/chain_arm/base-src')
    built={tag:compile_tree(o.toolchain,src,ROOT/('build/chain_arm/arm-'+tag)) for tag,src in (('base',base),('work',ROOT))}
    emus={tag:Emu(elf) for tag,(elf,_) in built.items()};empty={tag:run(e,255,(),o.input,8,8)[0] for tag,e in emus.items()}
    params=[float(x) for x in o.params.split(',') if x];want={int(x) for x in o.types.split(',') if x}
    rows=[]
    for name,chain in (factory_chains() if o.presets else ()):
        rb,rw=run(emus['base'],0,(),o.input,chain=chain),run(emus['work'],0,(),o.input,chain=chain)
        if rb is None or rw is None:print('%-16s refused'%name);continue
        rows.append(compare(0,name,rb,rw,empty))
    for t,n in (() if o.presets else names()):
        if t in SKIP or (want and t not in want):continue
        rb,rw=run(emus['base'],t,params,o.input),run(emus['work'],t,params,o.input)
        if rb is None or rw is None:print('%3d %-12s refused'%(t,n));continue
        rows.append(compare(t,n,rb,rw,empty))
    sb,sw=built['base'][1],built['work'][1]
    for m in sorted(set(sb)|set(sw)):
        if sb.get(m)!=sw.get(m):print('overlay %-14s %5s -> %5s bytes'%(m,sb.get(m),sw.get(m)))
    if o.json:Path(o.json).write_text(json.dumps(dict(rows=rows,overlay_bytes=dict(base=sb,work=sw)),indent=1))
if __name__=='__main__':main()
