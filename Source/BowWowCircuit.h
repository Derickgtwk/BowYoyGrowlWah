// =============================================================================
//  BowWowCircuit.h  -  Schaller "Bow-Wow / Yoy-Yoy" wah, factory-new emulation
//
//  Header-only, no JUCE dependency.  Clean (linear) model: the filter response of
//  the real circuit, with no distortion.
//
//  WHAT IS MODELLED  (nominal NOS parts, no wear / ageing)
//  --------------------------------------------------------
//   * Every R, C and L of the schematic, solved by nodal analysis + trapezoidal
//     rule (bilinear transform) at the host sample rate, with a PRE-INVERTED
//     matrix (inv_) that is re-inverted only when a control moves.
//   * Inductors L1 (1.7 H) and L2 (0.33 H), wound on an IEC P18/11 pot core, 3H1 ferrite:
//         - copper resistance (DCR) in series:  220 ohm / 60 ohm
//         - inter-turn capacitance across the winding: 100 pF / 80 pF
//         - core-loss resistance in parallel with the inductance: 100 k / 68 k
//           (Rp ~ L at constant loss angle, clamped to the 68-100 k nominal range)
//   * Transistors: BC109B-class, hFE = 320, replaced by their small-signal (hybrid-pi)
//     models at the DC operating point of THIS schematic on a fresh 9 V battery
//     (Reference/dc_op.py solves the real bias network: Ic = 0.284 / 0.348 / 0.689 mA).
//   * The guitar plugged into the input: open-circuit voltage behind a series
//     resistance and the pickup inductance.  The pedal's input impedance is low
//     (~17 kohm), so the pickup inductance rolls off the treble just like with the
//     real pedal.
//
//  NOT MODELLED: any non-linearity (transistor clipping, ferrite saturation), Early effect,
//  junction capacitances, noise, supply sag, temperature, component ageing.
//  (A full non-linear version was built and measured first: the ferrite never gets above
//  ~1 % of its saturation current in this circuit, so only the transistors would ever distort.)
//
//  CONTROLS
//  --------
//    setControls (wiper, yoy, sourceR, sourceL)
//       wiper : VR1 wiper measured from the GROUND end (0..1)
//               1.0 = most feedback = pedal "heel" (low peak, ~380 Hz)
//               0.0 = least feedback = pedal "toe" (high peak, ~1.75 kHz)
//       yoy   : 0 = WOW (switch open / NC), 1 = YOY (switch grounded);
//               intermediate values morph the switch resistance (click-free)
//       sourceR, sourceL : the guitar (may be changed while running)
//    process (ch, x)   input: guitar voltage (audio sample == volts); output: OUTPUT terminal voltage
// =============================================================================
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace bowwow
{

class Circuit
{
public:
    static constexpr int kMaxChannels = 2;

    //--------------------------------------------------------------------------
    //  Environment and defaults
    //--------------------------------------------------------------------------
    static constexpr double kDefaultSourceR = 10.0e3;  // ohm   (resistive source, no pickup)
    static constexpr double kDefaultSourceL = 1.0e-4;  // henry (negligible)
    static constexpr double kPotTotal  = 100.0e3;      // VR1
    static constexpr double kPotEnd    = 5.0e-4;       // wiper never quite reaches the ends
    static constexpr double kSwitchOn  = 1.0;          // switch closed to ground (ohm)
    static constexpr double kSwitchOff = 1.0e9;        // switch open / NC (ohm)

    //--------------------------------------------------------------------------
    //  Coils: P18/11, ferrite 3H1 (factory-new nominal values)
    //--------------------------------------------------------------------------
    static constexpr double kL1 = 1.7,    kL2 = 0.33;       // henry
    static constexpr double kDcr1 = 220.0, kDcr2 = 60.0;    // ohm, series
    static constexpr double kCp1 = 100e-12, kCp2 = 80e-12;  // farad, across the winding
    static constexpr double kRp1 = 100.0e3, kRp2 = 68.0e3;  // ohm, core loss (parallel to L)

    //--------------------------------------------------------------------------
    //  Transistors: BC109B (new), hFE 320.  gm = Ic / VT at the DC operating point.
    //--------------------------------------------------------------------------
    static constexpr double kBetaF = 320.0;
    static constexpr double kGm[3] = { 0.010979258328813968, 0.013449691646785663, 0.02666660533289952 };

    //--------------------------------------------------------------------------
    void prepare (double sampleRate)
    {
        T_ = 1.0 / sampleRate;
        buildBase();
        srcL_ = {};
        reset();
        lastWiper_ = lastYoy_ = lastR_ = lastL_ = -1.0;   // force first rebuild
        setControls (0.5, 0.0);
    }

    void reset()
    {
        for (auto& c : caps_)  c.ih.fill (0.0);
        for (auto& l : inds_)  l.ih.fill (0.0);
        srcL_.ih.fill (0.0);
        srcL_.vLast.fill (0.0);
    }

    // copies one channel's complete state to another (lets identical L/R input be processed only once)
    void copyChannelState (int from, int to) noexcept
    {
        const auto f = (size_t) from, t = (size_t) to;
        for (auto& c : caps_) c.ih[t] = c.ih[f];
        for (auto& l : inds_) l.ih[t] = l.ih[f];
        srcL_.ih[t] = srcL_.ih[f];
        srcL_.vLast[t] = srcL_.vLast[f];
    }

    void setControls (double wiperFromGround, double yoyAmount,
                      double sourceR = kDefaultSourceR, double sourceL = kDefaultSourceL)
    {
        wiperFromGround = std::min (std::max (wiperFromGround, kPotEnd), 1.0 - kPotEnd);
        yoyAmount       = std::min (std::max (yoyAmount, 0.0), 1.0);
        sourceR         = std::min (std::max (sourceR, 10.0), 1.0e6);
        sourceL         = std::min (std::max (sourceL, 1.0e-4), 100.0);

        if (wiperFromGround == lastWiper_ && yoyAmount == lastYoy_ && sourceR == lastR_ && sourceL == lastL_)
            return;
        lastWiper_ = wiperFromGround;
        lastYoy_   = yoyAmount;
        lastR_     = sourceR;
        lastL_     = sourceL;

        // Pickup inductor: keep its CURRENT continuous when L changes
        // (history = i + g*v  ->  history' = history + (g' - g) * v).
        const double gNew = T_ / (2.0 * sourceL);
        if (gNew != srcL_.g)
        {
            for (size_t ch = 0; ch < (size_t) kMaxChannels; ++ch)
                srcL_.ih[ch] += (gNew - srcL_.g) * srcL_.vLast[ch];
            srcL_.g = gNew;
        }
        sourceG_ = 1.0 / sourceR;

        Mat y = base_;
        stampG (y, Src, Gnd, sourceG_);                                    // source resistance
        stampG (y, Src, In,  srcL_.g);                                     // pickup inductance
        stampG (y, Nt, Nw,  1.0 / ((1.0 - wiperFromGround) * kPotTotal));  // VR1 upper part
        stampG (y, Nw, Gnd, 1.0 / (wiperFromGround * kPotTotal));          // VR1 lower part
        stampG (y, N8, Gnd, 1.0 / (kSwitchOn * std::pow (kSwitchOff / kSwitchOn, 1.0 - yoyAmount)));

        if (! invert (y, inv_))
            reset();                                                       // should never happen
    }

    //--------------------------------------------------------------------------
    //  One sample in, one sample out (audio sample == volts).
    //--------------------------------------------------------------------------
    double process (int ch, double vin) noexcept
    {
        const auto c = (size_t) ch;
        std::array<double, kN + 1> rhs {};
        std::array<double, kN + 1> v   {};

        rhs[Src]  = vin * sourceG_ - srcL_.ih[c];                          // Norton source + pickup-L history
        rhs[In]  += srcL_.ih[c];

        for (auto& cp : caps_)  { const double ih = cp.ih[c]; rhs[(size_t) cp.a] += ih; rhs[(size_t) cp.b] -= ih; }
        for (auto& l  : inds_)  { const double ih = l.ih[c];  rhs[(size_t) l.a]  -= ih; rhs[(size_t) l.b]  += ih; }

        // linear solve with the pre-inverted matrix  (v[kN] stays 0: ground)
        for (int i = 0; i < kN; ++i)
        {
            double s = 0.0;
            for (int j = 0; j < kN; ++j)
                s += inv_[(size_t) i][(size_t) j] * rhs[(size_t) j];
            v[(size_t) i] = s;
        }

        // update the energy-storage histories with the new voltages
        {
            const double vl = v[Src] - v[In];
            srcL_.ih[c]    = 2.0 * srcL_.g * vl + srcL_.ih[c];
            srcL_.vLast[c] = vl;
        }
        for (auto& cp : caps_)  { auto& ih = cp.ih[c]; ih = 2.0 * cp.g * (v[(size_t) cp.a] - v[(size_t) cp.b]) - ih; }
        for (auto& l  : inds_)  { auto& ih = l.ih[c];  ih = 2.0 * l.g  * (v[(size_t) l.a]  - v[(size_t) l.b])  + ih; }

        const double out = v[Out];
        if (! std::isfinite (out)) { reset(); return 0.0; }
        return out;
    }

private:
    // Circuit nodes (see schematic).  Gnd is mapped to the extra slot kN.
    enum Node { Src, In, N1, B1, E1, A, X, B, L1a, E2, B2, Nt, Nw, Nm, L2a, N8, B3, C3, E3, N9, Out, kN };
    static constexpr int Gnd = kN;

    using Mat = std::array<std::array<double, kN>, kN>;

    struct Reactive
    {
        int a, b;                                     // node indices (Gnd = kN)
        double g;                                     // companion conductance
        std::array<double, kMaxChannels> ih {};       // history current
    };

    struct PickupInductor
    {
        double g = 0.0;                                // T / (2 L)
        std::array<double, kMaxChannels> ih {}, vLast {};
    };

    static void stampG (Mat& m, int a, int b, double g)
    {
        if (a < kN) m[(size_t) a][(size_t) a] += g;
        if (b < kN) m[(size_t) b][(size_t) b] += g;
        if (a < kN && b < kN) { m[(size_t) a][(size_t) b] -= g; m[(size_t) b][(size_t) a] -= g; }
    }

    // current gm * (v[cp] - v[cn]) flows from node 'from' to node 'to'
    static void stampGm (Mat& m, int from, int to, int cp, int cn, double gm)
    {
        auto add = [&m] (int r, int c, double val)
        {
            if (r < kN && c < kN) m[(size_t) r][(size_t) c] += val;
        };
        add (from, cp, +gm);  add (from, cn, -gm);
        add (to,   cp, -gm);  add (to,   cn, +gm);
    }

    void buildBase()
    {
        base_ = {};
        caps_.clear();
        inds_.clear();
        caps_.reserve (16);
        inds_.reserve (4);

        auto R = [this] (int a, int b, double ohm) { stampG (base_, a, b, 1.0 / ohm); };
        auto C = [this] (int a, int b, double farad)
        {
            Reactive c { a, b, 2.0 * farad / T_, {} };
            stampG (base_, a, b, c.g);
            caps_.push_back (c);
        };
        auto L = [this] (int a, int b, double henry)
        {
            Reactive l { a, b, T_ / (2.0 * henry), {} };
            stampG (base_, a, b, l.g);
            inds_.push_back (l);
        };

        // ---- input (guitar source R + pickup L are stamped in setControls) ------
        R (In, Gnd, 27.0e3);                          // R2
        R (In, N1, 47.0e3);   C (N1, B1, 10.0e-6);    // R1, C1

        // ---- Q1  (common emitter, R5 un-bypassed) ---------------------------
        R (B1, E1, kBetaF / kGm[0]);  stampGm (base_, A, E1, B1, E1, kGm[0]);
        R (E1, Gnd, 470.0);                           // R5
        R (B1, X, 1.0e3);                             // R3  (feedback into base)
        R (A, Gnd, 15.0e3);                           // R4

        // ---- bias network + L1 coil ---------------------------------------------
        R (A, B, 470.0e3);                            // R7
        R (B, Gnd, 100.0e3);  C (B, Gnd, 10.0e-6);    // R8 || C6
        R (B, L1a, kDcr1);                            // L1 copper resistance
        L (L1a, X, kL1);                              // L1 (ideal part)
        R (L1a, X, kRp1);                             // L1 core loss
        C (B, X, kCp1);                               // L1 inter-turn capacitance

        // ---- Q2 emitter follower + VR1 network --------------------------------
        R (A, B2, 470.0e3);                           // R6
        C (A, Nt, 0.25e-6);                           // C4   (VR1 stamped in setControls)
        C (Nw, B2, 0.022e-6);                         // C5
        R (B2, E2, kBetaF / kGm[1]);  stampGm (base_, Gnd, E2, B2, E2, kGm[1]);
        R (E2, Gnd, 10.0e3);                          // R11
        C (E2, X, 4.7e-9);                            // C7

        // ---- Yoy-Yoy branch: L2 coil - C8 - (R9 || switch) ---------------------
        R (X, L2a, kDcr2);                            // L2 copper resistance
        L (L2a, Nm, kL2);                             // L2 (ideal part)
        R (L2a, Nm, kRp2);                            // L2 core loss
        C (X, Nm, kCp2);                              // L2 inter-turn capacitance
        C (Nm, N8, 0.022e-6);                         // C8
        R (N8, Gnd, 1.0e6);                           // R9   (switch stamped in setControls)

        // ---- Q3 output stage ---------------------------------------------------
        C (A, B3, 10.0e-6);                           // C3
        R (B3, C3, 1.0e6);                            // R12
        R (B3, E3, kBetaF / kGm[2]);  stampGm (base_, C3, E3, B3, E3, kGm[2]);
        R (E3, Gnd, 2.2e3);                           // R14
        R (C3, Gnd, 6.8e3);                           // R13
        C (C3, N9, 10.0e-6);                          // C9
        R (N9, Out, 4.7e3);                           // R15
        R (Out, Gnd, 6.8e3);                          // R16
    }

    // Gauss-Jordan inverse with partial pivoting.
    static bool invert (Mat a, Mat& inv)
    {
        for (int i = 0; i < kN; ++i)
            for (int j = 0; j < kN; ++j)
                inv[(size_t) i][(size_t) j] = (i == j) ? 1.0 : 0.0;

        for (int col = 0; col < kN; ++col)
        {
            int piv = col;
            double best = std::abs (a[(size_t) col][(size_t) col]);
            for (int r = col + 1; r < kN; ++r)
                if (std::abs (a[(size_t) r][(size_t) col]) > best)
                    { best = std::abs (a[(size_t) r][(size_t) col]); piv = r; }

            if (best < 1.0e-300)
                return false;

            if (piv != col)
            {
                std::swap (a  [(size_t) piv], a  [(size_t) col]);
                std::swap (inv[(size_t) piv], inv[(size_t) col]);
            }

            const double d = 1.0 / a[(size_t) col][(size_t) col];
            for (int j = 0; j < kN; ++j) { a[(size_t) col][(size_t) j] *= d;  inv[(size_t) col][(size_t) j] *= d; }

            for (int r = 0; r < kN; ++r)
            {
                if (r == col) continue;
                const double f = a[(size_t) r][(size_t) col];
                if (f == 0.0) continue;
                for (int j = 0; j < kN; ++j)
                {
                    a  [(size_t) r][(size_t) j] -= f * a  [(size_t) col][(size_t) j];
                    inv[(size_t) r][(size_t) j] -= f * inv[(size_t) col][(size_t) j];
                }
            }
        }
        return true;
    }

    double T_ = 1.0 / 48000.0;
    double lastWiper_ = -1.0, lastYoy_ = -1.0, lastR_ = -1.0, lastL_ = -1.0;
    double sourceG_ = 1.0 / kDefaultSourceR;
    PickupInductor srcL_;

    Mat base_ {};
    Mat inv_  {};
    std::vector<Reactive> caps_, inds_;
};

} // namespace bowwow
