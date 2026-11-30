"""Reference model of the Schaller Bow-Wow / Yoy-Yoy (new-old-stock, nominal parts).

  * every R, C, L of the schematic, plus the coil parasitics of the P18/11-3H1 inductors
    (DCR, inter-turn capacitance, core-loss resistance),
  * transistors: BC109B-class, hFE = 320, linearised at the 9 V DC operating point (dc_op.py),
  * source: guitar open-circuit voltage behind a series R and the pickup inductance.

Gives the small-signal frequency response and the poles that verify.py compares the C++ core against."""
import numpy as np, scipy.linalg as sla
import dc_op

# ---- transistor small-signal data (from the DC solve) ---------------------------------
BETA = dc_op.BETA
GM = [dc_op.out[q]["gm"] for q in ("Q1", "Q2", "Q3")]
RPI = [BETA/g for g in GM]

# ---- coil parasitics (nominal, factory-new winding on P18/11 3H1) ----------------------
L1_H, L2_H     = 1.7, 0.33
DCR1, DCR2     = 220.0, 60.0          # ohm
CP1, CP2       = 100e-12, 80e-12      # inter-turn capacitance
RP1, RP2       = 100e3, 68e3          # core-loss resistance (Rp ~ L: top / bottom of 68-100 k)

names = ["src","in","n1","b1","e1","A","X","B","l1a","e2","b2","nt","nw","nm","l2a","n8","b3","c3","e3","n9","out"]
N = len(names); ix = {n: i for i, n in enumerate(names)}
def idx(n): return None if n == "0" else ix[n]

def build(pos, yoy, Rs=10e3, Rsw_on=1.0, Rsw_open=1e12, Rtot=100e3, Lsrc=1e-4):
    """Returns G, C (nodal matrices) and the list of inductors (a, b, L)."""
    G = np.zeros((N, N)); C = np.zeros((N, N)); L = []
    def R(a, b, r):
        g = 1.0/r; ia, ib = idx(a), idx(b)
        if ia is not None: G[ia, ia] += g
        if ib is not None: G[ib, ib] += g
        if ia is not None and ib is not None: G[ia, ib] -= g; G[ib, ia] -= g
    def Cap(a, b, c):
        ia, ib = idx(a), idx(b)
        if ia is not None: C[ia, ia] += c
        if ib is not None: C[ib, ib] += c
        if ia is not None and ib is not None: C[ia, ib] -= c; C[ib, ia] -= c
    def gmsrc(frm, to, cp, cn, gm):      # current gm*(v_cp - v_cn) flows frm -> to
        for node, s in ((frm, +1), (to, -1)):
            i = idx(node)
            if i is None: continue
            for c, s2 in ((cp, +1), (cn, -1)):
                j = idx(c)
                if j is not None: G[i, j] += s*s2*gm
    R("src", "0", Rs); L.append(("src", "in", Lsrc))                  # guitar: R + pickup L
    R("in", "0", 27e3)                                                 # R2
    R("in", "n1", 47e3); Cap("n1", "b1", 10e-6)                        # R1, C1
    R("b1", "e1", RPI[0]); gmsrc("A", "e1", "b1", "e1", GM[0])         # Q1
    R("e1", "0", 470.0)                                                # R5
    R("b1", "X", 1e3)                                                  # R3
    R("A", "0", 15e3)                                                  # R4
    R("A", "B", 470e3); R("B", "0", 100e3); Cap("B", "0", 10e-6)       # R7, R8, C6
    # L1: B -DCR- l1a -(L1 || Rp)- X, inter-turn Cp across the whole winding
    R("B", "l1a", DCR1); L.append(("l1a", "X", L1_H)); R("l1a", "X", RP1); Cap("B", "X", CP1)
    R("A", "b2", 470e3)                                                # R6
    Cap("A", "nt", 0.25e-6)                                            # C4
    pos = min(max(pos, 1e-5), 1-1e-5)
    R("nt", "nw", (1-pos)*Rtot); R("nw", "0", pos*Rtot); Cap("nw", "b2", 0.022e-6)   # VR1, C5
    R("b2", "e2", RPI[1]); gmsrc("0", "e2", "b2", "e2", GM[1])         # Q2
    R("e2", "0", 10e3)                                                 # R11
    Cap("e2", "X", 4.7e-9)                                             # C7
    # L2: X -DCR- l2a -(L2 || Rp)- nm, inter-turn Cp across the whole winding
    R("X", "l2a", DCR2); L.append(("l2a", "nm", L2_H)); R("l2a", "nm", RP2); Cap("X", "nm", CP2)
    Cap("nm", "n8", 0.022e-6)                                          # C8
    R("n8", "0", 1e6)                                                  # R9
    R("n8", "0", Rsw_on if yoy else Rsw_open)                          # WOW-YOY switch
    Cap("A", "b3", 10e-6)                                              # C3
    R("b3", "c3", 1e6)                                                 # R12
    R("b3", "e3", RPI[2]); gmsrc("c3", "e3", "b3", "e3", GM[2])        # Q3
    R("e3", "0", 2.2e3)                                                # R14
    R("c3", "0", 6.8e3)                                                # R13
    Cap("c3", "n9", 10e-6)                                             # C9
    R("n9", "out", 4.7e3); R("out", "0", 6.8e3)                        # R15, R16
    return G, C, L

def freq_resp(f, pos, yoy, Rs=10e3, **kw):
    G, C, L = build(pos, yoy, Rs, **kw)
    out = np.zeros(len(f), complex)
    for k, fk in enumerate(f):
        s = 2j*np.pi*fk
        Y = G + s*C
        for a, b, l in L:
            g = 1/(s*l); ia, ib = idx(a), idx(b)
            Y[ia, ia] += g; Y[ib, ib] += g; Y[ia, ib] -= g; Y[ib, ia] -= g
        rhs = np.zeros(N, complex); rhs[ix["src"]] = 1.0/Rs      # Vs = 1 V
        out[k] = np.linalg.solve(Y, rhs)[ix["out"]]
    return out

def poles(pos, yoy, Rs=10e3, **kw):
    G, C, L = build(pos, yoy, Rs, **kw)
    nL = len(L); M = N + nL
    E = np.zeros((M, M)); A = np.zeros((M, M))
    E[:N, :N] = C; A[:N, :N] = -G
    for k, (a, b, l) in enumerate(L):
        ia, ib = idx(a), idx(b)
        E[N+k, N+k] = l
        A[ia, N+k] -= 1; A[ib, N+k] += 1
        A[N+k, ia] += 1; A[N+k, ib] -= 1
    w = sla.eig(A, E, right=False)
    return w[np.isfinite(w)]
