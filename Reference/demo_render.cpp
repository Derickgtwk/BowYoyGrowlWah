// Renders demo_growl_wah.wav : Karplus-Strong power chord -> Bow-Yoy Growl-Wah core (same maths as the plugin).
// The model is linear, so the final peak normalisation only sets the listening level.
//   0-8 s  : WOW  (Line / DI)        pedal swept heel <-> toe, 0.5 Hz
//   8-16 s : YOY YOY (Line / DI)
//  16-24 s : WOW with a hot humbucker feeding the (low-impedance) input
// Build:  g++ -O2 -std=c++17 demo_render.cpp -o demo_render && ./demo_render
#include "../Source/BowWowCircuit.h"
#include <cstdio>
#include <cstdint>
#include <random>
#include <vector>

struct KS {   // Karplus-Strong plucked string
    std::vector<double> d; size_t i = 0;
    void pluck(double f, double fs, std::mt19937& r) {
        d.assign((size_t)(fs / f), 0.0); std::uniform_real_distribution<double> u(-1, 1);
        for (auto& x : d) x = u(r);
        i = 0;
    }
    double tick() {
        if (d.empty()) return 0.0;
        double y = d[i], nx = d[(i + 1) % d.size()];
        d[i] = 0.9965 * (0.5 * (y + nx)); i = (i + 1) % d.size(); return y;
    }
};

int main()
{
    const double fs = 48000.0; const int secs = 24; const int N = (int)(fs * secs);
    bowwow::Circuit c; c.prepare(fs);
    std::mt19937 rng(7);
    KS s[3]; const double notes[3] = { 82.41, 123.47, 164.81 };    // E2 B2 E3
    std::vector<double> in(N), out(N);
    double yoy = 0.0;

    for (int n = 0; n < N; ++n)
    {
        const double t = n / fs;
        if (n % (int)(fs * 0.75) == 0) for (int k = 0; k < 3; ++k) s[k].pluck(notes[k], fs, rng);
        double x = 0; for (auto& k : s) x += k.tick();
        in[n] = 0.1 * x;

        const double knob = 0.5 - 0.5 * std::cos(2 * M_PI * 0.5 * t);       // 0..1
        const double target = (t >= 8.0 && t < 16.0) ? 1.0 : 0.0;
        yoy += (target - yoy) * (1.0 / (0.040 * fs / 4.0));
        const bool hot = t >= 16.0;
        if (n % 16 == 0) { const double u = 1.0 - knob; c.setControls(u * u, yoy, hot ? 14000.0 : 500.0, hot ? 8.0 : 1.0e-4); }
        const double trim = std::pow(10.0, (hot ? -0.07 : -7.05) / 20.0);   // same level trims as the plugin
        out[n] = c.process(0, in[n]) * trim;
    }

    double pk = 0; for (double y : out) pk = std::max(pk, std::abs(y));
    for (double& y : out) y *= 0.7079 / pk;                                 // peak at -3 dBFS

    const char* names[3] = { "WOW / Line", "YOY / Line", "WOW / Hot humbucker" };
    for (int part = 0; part < 3; ++part) {
        double pi = 0, ri = 0, po = 0, ro = 0; const int a = (int)(fs * (part * 8 + 1)), b = (int)(fs * (part * 8 + 8));
        for (int i = a; i < b; ++i) { pi = std::max(pi, std::abs(in[i])); ri += in[i]*in[i]; po = std::max(po, std::abs(out[i])); ro += out[i]*out[i]; }
        ri = std::sqrt(ri/(b-a)); ro = std::sqrt(ro/(b-a));
        printf("%-20s input peak %6.1f dBFS rms %6.1f | output peak %6.1f dBFS rms %6.1f\n", names[part],
               20*std::log10(pi), 20*std::log10(ri), 20*std::log10(po), 20*std::log10(ro));
    }

    FILE* f = fopen("demo_growl_wah.wav", "wb");
    auto w32 = [&](uint32_t v) { fwrite(&v, 4, 1, f); }; auto w16 = [&](uint16_t v) { fwrite(&v, 2, 1, f); };
    fwrite("RIFF", 1, 4, f); w32(36 + N * 2); fwrite("WAVEfmt ", 1, 8, f); w32(16); w16(1); w16(1);
    w32((uint32_t)fs); w32((uint32_t)fs * 2); w16(2); w16(16); fwrite("data", 1, 4, f); w32(N * 2);
    for (int n = 0; n < N; ++n) { double y = std::max(-1.0, std::min(1.0, out[n])); int16_t q = (int16_t)std::lround(y * 32767.0); fwrite(&q, 2, 1, f); }
    fclose(f); return 0;
}
