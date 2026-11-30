"""DC operating point of the Bow-Wow / Yoy-Yoy for a NEW (NOS) BC109B-class transistor.
Forward-active, 9 V supply, nominal resistor values.  Prints gm = Ic/VT for each transistor:
the constants kGm[] in Source/BowWowCircuit.h."""
import numpy as np
from scipy.optimize import fsolve, brentq

BETA = 320.0          # hFE of a new BC109B (user spec); BC549C reference was 520
VT   = 0.02585        # 300 K
IS   = 2.0e-3/np.exp(0.65/VT)    # VBE = 0.65 V @ 2 mA
VCC  = 9.0
R4,R5,R6,R7,R8,R3 = 15e3,470.,470e3,470e3,100e3,1e3
R10,R11 = 1e3,10e3
R12,R13,R14 = 1e6,6.8e3,2.2e3
DCR_L1 = 220.0       # ohm, series with L1 (B -> X) : carries the base-bias current

def emitter(vb, Re):
    f = lambda ve: ve - Re*IS*np.exp((vb-ve)/VT)*(BETA+1)/BETA
    ve = brentq(f, 0.0, max(vb,1e-9)); ic = IS*np.exp((vb-ve)/VT)
    return ve, ic

def eqs(x):
    vb1, vA, vb2, vb3, vc3 = x
    ve1, ic1 = emitter(vb1, R5); ib1 = ic1/BETA
    ve2, ic2 = emitter(vb2, R11); ib2 = ic2/BETA
    ve3, ic3 = emitter(vb3, R14); ib3 = ic3/BETA
    vB = vb1 + ib1*(R3 + DCR_L1)          # bias path: R7 -> B -> L1(DCR) -> X -> R3 -> base
    return [(VCC-vA)/R4 - ic1 - (vA-vb2)/R6 - (vA-vB)/R7,
            (vA-vB)/R7 - vB/R8 - ib1,
            (vA-vb2)/R6 - ib2,
            (vc3-vb3)/R12 - ib3,
            (VCC-vc3)/R13 - ic3 - ib3]

sol = fsolve(eqs,[0.78,4.8,4.4,0.8,6.0],xtol=1e-13)
vb1,vA,vb2,vb3,vc3 = sol
out = {}
for name,vb,Re,vc in (("Q1",vb1,R5,vA),("Q2",vb2,R11,None),("Q3",vb3,R14,vc3)):
    ve,ic = emitter(vb,Re); ib = ic/BETA
    if name=="Q2": vc = VCC - R10*(ic+ib)
    out[name] = dict(vb=vb,ve=ve,vc=vc,ic=ic,ib=ib,gm=ic/VT,vbe=vb-ve,vbc=vb-vc)
if __name__ == "__main__":
    print("residual",np.max(np.abs(eqs(sol))), " IS=%.4e A  beta=%g"%(IS,BETA))
    for n,d in out.items():
        print(f"{n}: VB={d['vb']:.4f} VE={d['ve']:.4f} VC={d['vc']:.4f} | VBE0={d['vbe']:.4f} VBC0={d['vbc']:.4f} "
              f"| Ic={d['ic']*1e3:.4f} mA Ib={d['ib']*1e6:.3f} uA gm={d['gm']*1e3:.4f} mS rpi={BETA/d['gm']:.0f}")
