import numpy as np
from scipy.optimize import fsolve, brentq

BETA = 520.0
VT   = 0.02585
IS   = 2.0e-3/np.exp(0.65/VT)   # VBE = 0.65 V @ 2 mA
VCC  = 9.0
R4,R5,R6,R7,R8,R3 = 15e3,470.,470e3,470e3,100e3,1e3
R11 = 10e3
R12,R13,R14 = 1e6,6.8e3,2.2e3

def emitter(vb, Re):
    f = lambda ve: ve - Re*IS*np.exp((vb-ve)/VT)*(BETA+1)/BETA
    ve = brentq(f, 0.0, max(vb,1e-9))
    ic = IS*np.exp((vb-ve)/VT)
    return ve, ic

def eqs(x):
    vb1, vA, vb2, vb3, vc3 = x
    ve1, ic1 = emitter(vb1, R5); ib1 = ic1/BETA
    ve2, ic2 = emitter(vb2, R11); ib2 = ic2/BETA
    ve3, ic3 = emitter(vb3, R14); ib3 = ic3/BETA
    vB = vb1 + ib1*R3
    return [(VCC-vA)/R4 - ic1 - (vA-vb2)/R6 - (vA-vB)/R7,
            (vA-vB)/R7 - vB/R8 - ib1,
            (vA-vb2)/R6 - ib2,
            (vc3-vb3)/R12 - ib3,
            (VCC-vc3)/R13 - ic3 - ib3]

sol=fsolve(eqs,[0.78,4.8,4.4,0.8,6.0],xtol=1e-13)
print("residual",np.max(np.abs(eqs(sol))))
vb1,vA,vb2,vb3,vc3=sol
for name,vb,Re in (("Q1",vb1,R5),("Q2",vb2,R11),("Q3",vb3,R14)):
    ve,ic=emitter(vb,Re); gm=ic/VT
    print(f"{name}: Vb={vb:.3f} Ve={ve:.3f} Ic={ic*1e3:.4f} mA  gm={gm*1e3:.4f} mS  rpi={BETA/gm:.1f}  re={1/gm:.1f}")
print("Vc1 (node A) =%.3f  Vc3 = %.3f"%(vA,vc3))
