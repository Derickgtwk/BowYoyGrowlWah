// Renders demo_growl_wah.wav : Karplus-Strong power chord -> Bow Wow / Yoy Yoy core.
//   0-8 s  : WOW  (knob swept heel<->toe, 0.5 Hz)     8-16 s : YOY YOY (same sweep)
// Build:  g++ -O2 -std=c++17 demo_render.cpp -o demo_render && ./demo_render
#include "../Source/BowWowCircuit.h"
#include <cstdio>
#include <cstdint>
#include <random>
#include <vector>

struct KS {   // Karplus-Strong plucked string
    std::vector<double> d; size_t i = 0; double lp = 0;
    void pluck(double f, double fs, std::mt19937& r) {
        d.assign((size_t)(fs / f), 0.0); std::uniform_real_distribution<double> u(-1, 1);
        for (auto& x : d) x = u(r);
        i = 0; lp = 0;
    }
    double tick() {
        if (d.empty()) return 0.0;
        double y = d[i], nx = d[(i + 1) % d.size()];
        d[i] = 0.9965 * (0.5 * (y + nx)); i = (i + 1) % d.size(); return y;
    }
};

int main()
{
    const double fs = 48000.0; const int secs = 16; const int N = (int)(fs * secs);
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
        in[n] = 0.2 * x;

        const double knob = 0.5 - 0.5 * std::cos(2 * M_PI * 0.5 * t);       // 0..1 triangle-ish
        const double target = t >= 8.0 ? 1.0 : 0.0;
        yoy += (target - yoy) * (1.0 / (0.040 * fs / 4.0));                 // ~40 ms smoothing
        if (n % 16 == 0) { const double u = 1.0 - knob; c.setControls(u * u, yoy); }
        out[n] = c.process(0, in[n]) * 0.5011872336272722;                  // -6 dB trim
    }

    auto stats = [&](const std::vector<double>& v, int a, int b, double& pk, double& rms) {
        pk = 0; rms = 0; for (int i = a; i < b; ++i) { pk = std::max(pk, std::abs(v[i])); rms += v[i] * v[i]; }
        rms = std::sqrt(rms / (b - a)); };
    for (int part = 0; part < 2; ++part) {
        double pi, ri, po, ro; int a = (int)(fs * (part * 8 + 1)), b = (int)(fs * (part * 8 + 8));
        stats(in, a, b, pi, ri); stats(out, a, b, po, ro);
        printf("%s: input peak %.1f dBFS rms %.1f dBFS | output peak %.1f dBFS rms %.1f dBFS\n", part ? "YOY" : "WOW",
               20 * std::log10(pi), 20 * std::log10(ri), 20 * std::log10(po), 20 * std::log10(ro));
    }

    FILE* f = fopen("demo_growl_wah.wav", "wb");
    auto w32 = [&](uint32_t v) { fwrite(&v, 4, 1, f); }; auto w16 = [&](uint16_t v) { fwrite(&v, 2, 1, f); };
    fwrite("RIFF", 1, 4, f); w32(36 + N * 2); fwrite("WAVEfmt ", 1, 8, f); w32(16); w16(1); w16(1);
    w32((uint32_t)fs); w32((uint32_t)fs * 2); w16(2); w16(16); fwrite("data", 1, 4, f); w32(N * 2);
    for (int n = 0; n < N; ++n) { double y = std::max(-1.0, std::min(1.0, out[n])); int16_t q = (int16_t)std::lround(y * 32767.0); fwrite(&q, 2, 1, f); }
    fclose(f); return 0;
}
