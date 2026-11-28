"""Small-signal model of Schaller Bow-Wow / Yoy-Yoy (all schematic components).
Transistors: BC549C reference, linearised at the DC operating point (see dc_op.py)."""
import numpy as np, scipy.linalg as sla

BETA=520.0
GM1,GM2,GM3 = 11.3326e-3, 13.7094e-3, 29.6130e-3
RPI = [BETA/g for g in (GM1,GM2,GM3)]

names=["in","n1","b1","e1","A","X","B","e2","b2","nt","nw","nm","n8","b3","c3","e3","n9","out"]
N=len(names); ix={n:i for i,n in enumerate(names)}
def idx(n): return None if n=="0" else ix[n]

def build(pos, yoy, Rs=10e3, Rsw_on=1.0, Rsw_open=1e12, Rtot=100e3, rp_sw=None):
    G=np.zeros((N,N)); C=np.zeros((N,N)); L=[]
    def R(a,b,r):
        g=1.0/r; ia,ib=idx(a),idx(b)
        if ia is not None: G[ia,ia]+=g
        if ib is not None: G[ib,ib]+=g
        if ia is not None and ib is not None: G[ia,ib]-=g; G[ib,ia]-=g
    def Cap(a,b,c):
        ia,ib=idx(a),idx(b)
        if ia is not None: C[ia,ia]+=c
        if ib is not None: C[ib,ib]+=c
        if ia is not None and ib is not None: C[ia,ib]-=c; C[ib,ia]-=c
    def gmsrc(frm,to,cp,cn,gm):      # current gm*(v_cp-v_cn) flows frm -> to
        for node,s in ((frm,+1),(to,-1)):
            i=idx(node)
            if i is None: continue
            for c,s2 in ((cp,+1),(cn,-1)):
                j=idx(c)
                if j is not None: G[i,j]+=s*s2*gm
    R("in","0",Rs)                       # source conductance (Norton)
    R("in","0",27e3)                     # R2
    R("in","n1",47e3); Cap("n1","b1",10e-6)         # R1, C1
    R("b1","e1",RPI[0]); gmsrc("A","e1","b1","e1",GM1); R("e1","0",470.)   # Q1,R5
    R("b1","X",1e3)                      # R3
    R("A","0",15e3)                      # R4
    R("A","B",470e3); R("B","0",100e3); Cap("B","0",10e-6)                 # R7,R8,C6
    L.append(("B","X",1.7))              # L1
    R("A","b2",470e3)                    # R6
    Cap("A","nt",0.25e-6)                # C4
    pos=min(max(pos,1e-5),1-1e-5)
    R("nt","nw",(1-pos)*Rtot); R("nw","0",pos*Rtot); Cap("nw","b2",0.022e-6)  # VR1,C5
    R("b2","e2",RPI[1]); gmsrc("0","e2","b2","e2",GM2); R("e2","0",10e3)   # Q2,R11
    Cap("e2","X",4.7e-9)                 # C7
    L.append(("X","nm",0.33)); Cap("nm","n8",0.022e-6)                     # L2,C8
    R("n8","0",1e6)                      # R9
    R("n8","0", Rsw_on if yoy else Rsw_open)                               # WOW-YOY switch
    Cap("A","b3",10e-6)                  # C3
    R("b3","c3",1e6)                     # R12
    R("b3","e3",RPI[2]); gmsrc("c3","e3","b3","e3",GM3); R("e3","0",2.2e3) # Q3,R14
    R("c3","0",6.8e3)                    # R13
    Cap("c3","n9",10e-6)                 # C9
    R("n9","out",4.7e3); R("out","0",6.8e3)                                # R15,R16
    return G,C,L

def freq_resp(f, pos, yoy, Rs=10e3, **kw):
    G,C,L=build(pos,yoy,Rs,**kw)
    out=np.zeros(len(f),complex)
    for k,fk in enumerate(f):
        s=2j*np.pi*fk
        Y=G+s*C
        for a,b,l in L:
            g=1/(s*l); ia,ib=idx(a),idx(b)
            Y[ia,ia]+=g; Y[ib,ib]+=g; Y[ia,ib]-=g; Y[ib,ia]-=g
        rhs=np.zeros(N,complex); rhs[ix["in"]]=1.0/Rs      # Vs=1 V
        v=np.linalg.solve(Y,rhs)
        out[k]=v[ix["out"]]
    return out

def poles(pos,yoy,Rs=10e3,**kw):
    G,C,L=build(pos,yoy,Rs,**kw)
    nL=len(L); M=N+nL
    E=np.zeros((M,M)); A=np.zeros((M,M))
    E[:N,:N]=C; A[:N,:N]=-G
    for k,(a,b,l) in enumerate(L):
        ia,ib=idx(a),idx(b)
        E[N+k,N+k]=l
        # KCL: inductor current leaves a, enters b
        A[ia,N+k]-=1; A[ib,N+k]+=1
        A[N+k,ia]+=1; A[N+k,ib]-=1
    w=sla.eig(A,E,right=False)
    w=w[np.isfinite(w)]
    return w
