// =============================================================================
//  BowWowCircuit.h  -  Schaller "Bow Wow / Yoy Yoy" wah, small-signal emulation
//
//  Header-only, no JUCE dependency.
//
//  Method
//  ------
//  The schematic is solved as a *linear* network (nodal analysis) and integrated
//  with the trapezoidal rule (= bilinear transform) at the host sample rate.
//  Every R, C and L of the drawing is present, so the wah's resonance, its
//  feedback sweep and the Yoy-Yoy notch emerge from the circuit itself rather
//  than from a hand-tuned filter.
//
//  What is deliberately NOT modelled (as requested): transistor non-linearity,
//  saturation/clipping, noise, supply sag, HF transistor capacitances.
//  The three transistors are replaced by their small-signal (hybrid-pi) models,
//  linearised at the DC operating point of a BC549C (beta ~ 520, VBE ~ 0.65 V
//  @ 2 mA, 9 V supply).  The operating point was obtained by solving the real
//  bias network (R3..R8, R11..R14) - see the constants below.
//
//  Left out because they have no effect on the audio-band small-signal result:
//    C2 (supply decoupling)   R10 (Q2 collector; collector is an AC ground).
//
//  Controls
//  --------
//    setControls (wiper, yoy)
//       wiper : position of VR1's wiper measured from the GROUND end (0..1)
//               1.0 = most feedback = pedal "heel" (low peak, ~380 Hz)
//               0.0 = least feedback = pedal "toe"  (high peak, ~1.75 kHz)
//       yoy   : 0 = WOW (switch open / NC), 1 = YOY (switch grounded)
//               Intermediate values morph the switch resistance (click-free).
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
    //  Fixed environment assumptions
    //--------------------------------------------------------------------------
    static constexpr double kSourceR   = 10.0e3;   // guitar output impedance (ohm)
    static constexpr double kPotTotal  = 100.0e3;  // VR1
    static constexpr double kPotEnd    = 5.0e-4;   // wiper never quite reaches the ends
    static constexpr double kSwitchOn  = 1.0;      // switch closed to ground (ohm)
    static constexpr double kSwitchOff = 1.0e9;    // switch open / NC (ohm)

    // BC549C reference, linearised at the DC operating point of THIS schematic
    //   Q1: Ic = 0.2929 mA   Q2: Ic = 0.3544 mA   Q3: Ic = 0.7655 mA
    static constexpr double kBeta = 520.0;
    static constexpr double kGm1  = 11.3326e-3;    // Ic1 / Vt
    static constexpr double kGm2  = 13.7094e-3;
    static constexpr double kGm3  = 29.6130e-3;

    //--------------------------------------------------------------------------
    void prepare (double sampleRate)
    {
        fs_ = sampleRate;
        buildBase();
        reset();
        lastWiper_ = lastYoy_ = -1.0;          // force first rebuild
        setControls (0.5, 0.0);
    }

    void reset()
    {
        for (auto& c : caps_)  c.ih.fill (0.0);
        for (auto& l : inds_)  l.ih.fill (0.0);
    }

    void setControls (double wiperFromGround, double yoyAmount)
    {
        wiperFromGround = std::min (std::max (wiperFromGround, kPotEnd), 1.0 - kPotEnd);
        yoyAmount       = std::min (std::max (yoyAmount, 0.0), 1.0);

        if (wiperFromGround == lastWiper_ && yoyAmount == lastYoy_)
            return;
        lastWiper_ = wiperFromGround;
        lastYoy_   = yoyAmount;

        Mat y = base_;
        stampG (y, Nt, Nw,  1.0 / ((1.0 - wiperFromGround) * kPotTotal));  // VR1 upper part
        stampG (y, Nw, Gnd, 1.0 / (wiperFromGround * kPotTotal));          // VR1 lower part
        stampG (y, N8, Gnd, 1.0 / (kSwitchOn * std::pow (kSwitchOff / kSwitchOn, 1.0 - yoyAmount)));

        if (! invert (y, inv_))
            reset();                                                       // should never happen
    }

    // Input: guitar open-circuit voltage (use the audio sample as volts).
    // Output: voltage at the OUTPUT terminal (before any makeup gain).
    double process (int ch, double vin) noexcept
    {
        std::array<double, kN + 1> rhs {};
        std::array<double, kN + 1> v   {};

        rhs[In] = vin / kSourceR;                                          // Norton source

        for (auto& c : caps_)  { const double ih = c.ih[(size_t) ch]; rhs[(size_t) c.a] += ih; rhs[(size_t) c.b] -= ih; }
        for (auto& l : inds_)  { const double ih = l.ih[(size_t) ch]; rhs[(size_t) l.a] -= ih; rhs[(size_t) l.b] += ih; }

        for (int i = 0; i < kN; ++i)
        {
            double s = 0.0;
            for (int j = 0; j < kN; ++j)
                s += inv_[(size_t) i][(size_t) j] * rhs[(size_t) j];
            v[(size_t) i] = s;
        }
        // v[kN] stays 0  (ground)

        for (auto& c : caps_)  { auto& ih = c.ih[(size_t) ch]; ih = 2.0 * c.g * (v[(size_t) c.a] - v[(size_t) c.b]) - ih; }
        for (auto& l : inds_)  { auto& ih = l.ih[(size_t) ch]; ih = 2.0 * l.g * (v[(size_t) l.a] - v[(size_t) l.b]) + ih; }

        return v[Out];
    }

private:
    // Circuit nodes (see schematic).  Gnd is mapped to the extra slot kN.
    enum Node { In, N1, B1, E1, A, X, B, E2, B2, Nt, Nw, Nm, N8, B3, C3, E3, N9, Out, kN };
    static constexpr int Gnd = kN;

    using Mat = std::array<std::array<double, kN>, kN>;

    struct Reactive
    {
        int a, b;                                     // node indices (Gnd = kN)
        double g;                                     // companion conductance
        std::array<double, kMaxChannels> ih {};       // history current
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
        const double T = 1.0 / fs_;
        base_ = {};
        caps_.clear();
        inds_.clear();

        auto R = [this] (int a, int b, double ohm) { stampG (base_, a, b, 1.0 / ohm); };
        auto C = [this, T] (int a, int b, double farad)
        {
            Reactive c { a, b, 2.0 * farad / T, {} };
            stampG (base_, a, b, c.g);
            caps_.push_back (c);
        };
        auto L = [this, T] (int a, int b, double henry)
        {
            Reactive l { a, b, T / (2.0 * henry), {} };
            stampG (base_, a, b, l.g);
            inds_.push_back (l);
        };

        const double rpi1 = kBeta / kGm1, rpi2 = kBeta / kGm2, rpi3 = kBeta / kGm3;

        // ---- input ----------------------------------------------------------
        R (In, Gnd, kSourceR);                        // guitar source resistance (Norton)
        R (In, Gnd, 27.0e3);                          // R2
        R (In, N1, 47.0e3);   C (N1, B1, 10.0e-6);    // R1, C1

        // ---- Q1  (common emitter, R5 un-bypassed) ---------------------------
        R (B1, E1, rpi1);  stampGm (base_, A, E1, B1, E1, kGm1);
        R (E1, Gnd, 470.0);                           // R5
        R (B1, X, 1.0e3);                             // R3  (feedback into base)
        R (A, Gnd, 15.0e3);                           // R4

        // ---- bias / L1 branch -----------------------------------------------
        R (A, B, 470.0e3);                            // R7
        R (B, Gnd, 100.0e3);  C (B, Gnd, 10.0e-6);    // R8 || C6
        L (B, X, 1.7);                                // L1

        // ---- Q2 emitter follower + VR1 network --------------------------------
        R (A, B2, 470.0e3);                           // R6
        C (A, Nt, 0.25e-6);                           // C4   (VR1 stamped in setControls)
        C (Nw, B2, 0.022e-6);                         // C5
        R (B2, E2, rpi2);  stampGm (base_, Gnd, E2, B2, E2, kGm2);
        R (E2, Gnd, 10.0e3);                          // R11
        C (E2, X, 4.7e-9);                            // C7

        // ---- Yoy-Yoy branch: L2 - C8 - (R9 || switch) -------------------------
        L (X, Nm, 0.33);                              // L2
        C (Nm, N8, 0.022e-6);                         // C8
        R (N8, Gnd, 1.0e6);                           // R9   (switch stamped in setControls)

        // ---- Q3 output stage ---------------------------------------------------
        C (A, B3, 10.0e-6);                           // C3
        R (B3, C3, 1.0e6);                            // R12
        R (B3, E3, rpi3);  stampGm (base_, C3, E3, B3, E3, kGm3);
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

    double fs_ = 48000.0;
    double lastWiper_ = -1.0, lastYoy_ = -1.0;

    Mat base_ {};
    Mat inv_  {};
    std::vector<Reactive> caps_, inds_;
};

} // namespace bowwow
