// Test harness for Source/BowWowCircuit.h (plain g++, no JUCE).
//   ir     <fs> <wiper> <yoy> <N> <out.bin> <Rs> <Ls>   impulse response at the host rate
//   copy   <fs>                                          single-channel shortcut (copyChannelState) is exact
//   stress <fs>                                          everything moving at once, loud noise, NaN check
//   bench  <fs>                                          CPU cost (stereo)
#include "../Source/BowWowCircuit.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>
#include <vector>

int main(int, char** argv)
{
    const std::string mode = argv[1];
    const double fs = atof(argv[2]);

    if (mode == "ir")
    {
        const double wiper = atof(argv[3]), yoy = atof(argv[4]); const int N = atoi(argv[5]);
        const double rs = atof(argv[7]), ls = atof(argv[8]);
        bowwow::Circuit c; c.prepare(fs); c.setControls(wiper, yoy, rs, ls);
        std::vector<double> h((size_t) N);
        for (int n = 0; n < N; ++n) h[(size_t) n] = c.process(0, n == 0 ? 1.0 : 0.0);
        FILE* f = fopen(argv[6], "wb"); fwrite(h.data(), sizeof(double), h.size(), f); fclose(f);
        return 0;
    }
    if (mode == "copy")
    {
        bowwow::Circuit a, b; a.prepare(fs); b.prepare(fs);
        a.setControls(0.3, 0.0, 6000.0, 2.4); b.setControls(0.3, 0.0, 6000.0, 2.4);
        double worst = 0.0; const int N = (int) (fs * 2.0);
        for (int n = 0; n < N; ++n)
        {
            const double x = 0.3 * std::sin(2 * M_PI * 440.0 * (double) n / fs) + 0.05 * std::sin(2 * M_PI * 3100.0 * (double) n / fs);
            const double a0 = a.process(0, x), a1 = a.process(1, x);          // reference: both channels run
            const double b0 = b.process(0, x);                                // test: only channel 0 runs ...
            if (n == N / 2) b.copyChannelState(0, 1);                          // ... until here
            if (n > N / 2) worst = std::max(worst, std::abs(b.process(1, x) - a1));
            worst = std::max(worst, std::abs(b0 - a0));
        }
        printf("copyChannelState: worst |difference| vs two-channel reference = %.3g\n", worst);
        return worst < 1e-12 ? 0 : 1;
    }
    if (mode == "stress")
    {
        bowwow::Circuit c; c.prepare(fs);
        std::mt19937 rng(1); std::normal_distribution<double> nd(0.0, 0.25);
        double mx = 0, rms = 0; long cnt = 0; bool bad = false; double ys = 0;
        const int N = (int) (fs * 20);
        for (int n = 0; n < N; ++n)
        {
            if (n % 16 == 0)
            {
                const double t = (double) n / fs;
                const double wiper = 0.5 + 0.5 * std::sin(2 * M_PI * 0.7 * t);
                const double yoy = (0.5 + 0.5 * std::sin(2 * M_PI * 0.3 * t)) > 0.5 ? 1.0 : 0.0;
                ys += (yoy - ys) * 0.01;
                const double m = 0.5 + 0.5 * std::sin(2 * M_PI * 0.45 * t + 1.0);
                c.setControls(wiper * wiper, ys, 500.0 * std::pow(28.0, m), 1.0e-4 * std::pow(8.0e4, m));
            }
            const double x = nd(rng) * (1.0 + 0.9 * std::sin(2 * M_PI * 0.2 * (double) n / fs));
            const double y0 = c.process(0, x), y1 = c.process(1, -x);
            if (!std::isfinite(y0) || !std::isfinite(y1)) { bad = true; break; }
            mx = std::max(mx, std::max(std::abs(y0), std::abs(y1)));
            if (n > fs) { rms += y0 * y0; ++cnt; }
        }
        printf("stress fs=%.0f  bad=%d  max|y|=%.2f  rms=%.3f\n", fs, (int) bad, mx, std::sqrt(rms / (double) cnt));
        return bad ? 1 : 0;
    }
    if (mode == "bench")
    {
        bowwow::Circuit c; c.prepare(fs); c.setControls(0.25, 0.0, 500.0, 1e-4);
        const int N = (int) (fs * 10); double acc = 0;
        auto t0 = std::chrono::steady_clock::now();
        for (int n = 0; n < N; ++n) { const double x = 0.05 * std::sin(0.09 * (double) n); acc += c.process(0, x) + c.process(1, -x); }
        const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        printf("stereo, %.0f Hz: %.2f %% of one core (acc %.3f)\n", fs, s / 10.0 * 100.0, acc);
        return 0;
    }
    return 2;
}
