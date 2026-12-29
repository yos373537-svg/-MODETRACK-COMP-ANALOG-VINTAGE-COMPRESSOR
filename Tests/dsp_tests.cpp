#include "../Source/DSP/CompressorEngine.h"
#include <cstdio>
#include <vector>

static int failures = 0;
#define CHECK(c, msg) do { if (! (c)) { ++failures; std::printf ("FALLO: %s\n", msg); } } while (0)

static std::vector<float> run (mt::Settings s, double fs, float ampDb, mt::Meters* out = nullptr, float hz = 1000)
{
    mt::CompressorEngine e; e.prepare (fs); e.setSettings (s);
    std::vector<float> x ((size_t) fs);
    for (size_t i = 0; i < x.size(); ++i) x[i] = mt::dbToGain (ampDb) * (float) std::sin (6.283185307 * hz * (double) i / fs);
    mt::Meters m; e.process (x.data(), nullptr, (int) x.size(), m);
    if (out) *out = m;
    return x;
}
static float peakDb (const std::vector<float>& x)
{
    float p = 0; for (size_t i = x.size() / 2; i < x.size(); ++i) p = std::max (p, std::abs (x[i]));
    return mt::gainToDb (p);
}
static double harmonic (const std::vector<float>& x, double fs, int h)
{
    double re = 0, im = 0; const size_t n = x.size() / 2;
    for (size_t i = n; i < x.size(); ++i)
    { const double w = 6.283185307179586 * 1000.0 * h * (double) i / fs; re += x[i] * std::cos (w); im += x[i] * std::sin (w); }
    return std::sqrt (re * re + im * im) * 2.0 / (double) n;
}

int main()
{
    const char* names[] = { "VCA", "FET", "Optical", "Tube" };
    for (double fs : { 44100.0, 48000.0, 88200.0, 96000.0 })
        for (int model = 0; model < 4; ++model)
        {
            mt::Settings s; s.model = model; s.saturation = false;
            mt::Meters loud, quiet;
            const auto y = run (s, fs, -6, &loud);
            const auto q = run (s, fs, -45, &quiet);
            CHECK (loud.maxGrDb > 3.0f, "no comprime sobre el umbral");
            CHECK (quiet.maxGrDb < 0.01f, "comprime bajo el umbral");
            CHECK (std::abs (peakDb (q) + 45.0f) < 0.1f, "no es transparente bajo el umbral");
            for (float v : y) if (! std::isfinite (v)) { CHECK (false, "NaN"); break; }
            if (fs == 48000.0) std::printf ("%-8s salida %.2f dB  GR max %.2f dB\n", names[model], peakDb (y), loud.maxGrDb);
        }

    mt::Settings s; s.saturation = false;
    s.ratio = 2;  const float r2 = peakDb (run (s, 48000, -6));
    s.ratio = 10; const float r10 = peakDb (run (s, 48000, -6));
    CHECK (r10 < r2 - 2, "ratio sin efecto");

    s.mix = 0; s.inputDb = 6; s.outputDb = 6;
    CHECK (std::abs (peakDb (run (s, 48000, -6)) + 6.0f) < 0.01f, "mix 0 debe ser la senal original");

    mt::Settings d; d.thresholdDb = 0; d.drive = 0; const auto clean = run (d, 48000, -12);
    d.drive = 1; const auto hot = run (d, 48000, -12);
    const double thdClean = harmonic (clean, 48000, 3) / harmonic (clean, 48000, 1);
    const double thdHot = harmonic (hot, 48000, 3) / harmonic (hot, 48000, 1);
    std::printf ("H3 con drive 0%%: %.4f%%   drive 100%%: %.2f%%\n", thdClean * 100, thdHot * 100);
    CHECK (thdHot > thdClean * 10, "drive sin efecto");

    for (int i = -100; i <= 100; ++i) CHECK (std::abs (mt::safeClip ((float) i * 0.1f)) <= 0.9662f, "peak guard");

    std::printf (failures ? "%d FALLOS\n" : "DSP: todo correcto\n", failures);
    return failures != 0;
}
