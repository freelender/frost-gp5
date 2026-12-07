"""ARM emulator cost of BRTREM against H-TREM (same tree), per 64-sample block.

Compiles tools/brownface_arm_bench.c with the firmware's arm-none-eabi-gcc flags, runs
BRTREM block entry and H-TREM sample loop in the Unicorn Cortex-M4 emulator (as tools/pitch_arm_bench.py)
and prints instructions per block (mean, p99, max over chord/attack input) plus the
overlay module sizes. EMULATOR INSTRUCTION COUNTS, not pedal cycles: the pedal's
slot-load meter decides; H-TREM's measured pedal cost (engine/load_budget.h) scales them.

  <emu python> tools/brownface_arm_bench.py --toolchain <dir with arm-none-eabi-gcc> [--json out.json]
"""
import argparse,json,struct,sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
import pitch_arm_bench as pab

SETTINGS=[('HTREM default',0,(5.,60.,50.,0.,0.,0.,0.)),('HTREM fast, full',0,(12.,100.,100.,0.,0.,0.,0.)),
          ('BRTREM harmonic default',1,(4.,60.,700.,50.,0.,0.,0.)),('BRTREM harmonic square',1,(12.,100.,2000.,100.,0.,0.,0.)),
          ('BRTREM standard',1,(4.,60.,700.,50.,1.,0.,0.))]
def compile_tree(tc,out):
    out.mkdir(parents=True,exist_ok=True);(out/'bench.ld').write_text(pab.LD)
    bench=pab.wsl_path(ROOT/'tools/brownface_arm_bench.c');inc=pab.wsl_path(ROOT)
    pab.tool(tc,'arm-none-eabi-gcc',pab.FLAGS+['-I'+inc,'-c',bench,'-o',pab.wsl_path(out/'bench.o')])
    pab.tool(tc,'arm-none-eabi-gcc',pab.FLAGS+['-I'+inc,'-T',pab.wsl_path(out/'bench.ld'),bench,'-lgcc','-o',pab.wsl_path(out/'bench.elf')])
    sizes={}
    for line in pab.tool(tc,'arm-none-eabi-objdump',['-h',pab.wsl_path(out/'bench.o')]).splitlines():
        f=line.split()
        if len(f)>3 and f[1].startswith('.ovl.'):
            m=f[1][5:].split('.')[0];sizes[m]=sizes.get(m,0)+int(f[2],16)
    return out/'bench.elf',sizes
def measure(elf,blocks=1400):
    e=pab.Emu(elf);res={}
    for name,k,p in SETTINGS:
        e.u.mem_write(e.sym['bench_p'],struct.pack('<8f',*(list(p)+[0.]*8)[:8]));e.call('bench_reset',k)
        counts=[(e.call('bench_fill',0 if b<20 else 2),e.call('bench_block',k))[1] for b in range(blocks)]
        s=counts[40:];res[name]=dict(mean=round(sum(s)/len(s)),p99=sorted(s)[int(.99*len(s))],max=max(s))
    return res
def main():
    a=argparse.ArgumentParser(description=__doc__,formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument('--toolchain',required=True);a.add_argument('--json');o=a.parse_args()
    elf,sizes=compile_tree(o.toolchain,ROOT/'build/brownface/arm');r=measure(elf)
    for name,_,_ in SETTINGS:print('%-20s instructions/block mean %6d  p99 %6d  max %6d'%(name,r[name]['mean'],r[name]['p99'],r[name]['max']))
    t=r['HTREM default']['max']
    for n in ('BRTREM harmonic default','BRTREM harmonic square','BRTREM standard'):print('%s/H-TREM max ratio %.3f'%(n,r[n]['max']/t))
    for m in sorted(sizes):print('overlay %-8s %5d bytes'%(m,sizes[m]))
    if o.json:Path(o.json).write_text(json.dumps(dict(blocks=r,overlay_bytes=sizes),indent=1))
if __name__=='__main__':main()
