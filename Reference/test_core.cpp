#include "../Source/BowWowCircuit.h"
#include <cstdio>
#include <vector>
#include <random>
#include <cstdlib>

int main(int, char** argv)
{
    // usage: test_core ir <fs> <wiper> <yoy> <N> <out.bin>   |  test_core stress <fs>
    std::string mode = argv[1];
    if (mode == "ir")
    {
        double fs = atof(argv[2]), wiper = atof(argv[3]), yoy = atof(argv[4]);
        int N = atoi(argv[5]);
        bowwow::Circuit c; c.prepare(fs); c.setControls(wiper, yoy);
        std::vector<double> h(N);
        for (int n = 0; n < N; ++n) h[n] = c.process(0, n == 0 ? 1.0 : 0.0);
        FILE* f = fopen(argv[6], "wb"); fwrite(h.data(), sizeof(double), N, f); fclose(f);
        return 0;
    }
    if (mode == "stress")
    {
        double fs = atof(argv[2]);
        bowwow::Circuit c; c.prepare(fs);
        std::mt19937 rng(1); std::normal_distribution<double> nd(0.0, 0.05);
        double mx = 0; bool bad = false; double rms = 0; long cnt = 0;
        int N = (int)(fs * 20);
        for (int n = 0; n < N; ++n)
        {
            if (n % 16 == 0)
            {
                double t = n / fs;
                double wiper = 0.5 + 0.5 * std::sin(2 * M_PI * 0.7 * t);       // fast sweep
                double yoy   = 0.5 + 0.5 * std::sin(2 * M_PI * 0.3 * t) > 0.5 ? 1.0 : 0.0; // toggled
                // smooth the yoy like the plugin does
                static double ys = 0; ys += (yoy - ys) * 0.01 * 16 / 16.0;
                c.setControls(wiper * wiper, ys);
            }
            double x = nd(rng);
            double y0 = c.process(0, x), y1 = c.process(1, x);
            if (!std::isfinite(y0) || !std::isfinite(y1)) { bad = true; break; }
            mx = std::max(mx, std::max(std::abs(y0), std::abs(y1)));
            if (n > fs) { rms += y0 * y0; cnt++; }
        }
        printf("stress fs=%.0f  bad=%d  max|y|=%.4f  rms=%.4f\n", fs, (int)bad, mx, std::sqrt(rms / cnt));
        return bad ? 1 : 0;
    }
}
