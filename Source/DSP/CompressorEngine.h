// Motor de compresion. C++ puro: no depende de JUCE ni de la interfaz.
#pragma once
#include <algorithm>
#include <cmath>

namespace mt
{
enum Model { VCA = 0, FET, Optical, Tube, numModels };

struct Settings
{
    float inputDb = 0, thresholdDb = -18, ratio = 4, outputDb = 0, mix = 1, drive = 0.25f;
    float attackMs = 10, releaseMs = 150, character = 0.4f, scHpfHz = 20;
    int   model = VCA;
    bool  saturation = true, limit = false, link = true, autoGain = false;
};

struct Meters { float inPower = 0, outPower = 0, maxGrDb = 0; };

// Rasgos de cada modelo (inspirados en familias de circuitos, no en un equipo concreto)
struct Voice
{
    float kneeDb, attackScale, releaseScale, rmsMs;
    float satGain, evenAmount;          // saturacion
    float slowAttackMs, slowReleaseMul, slowDepth; // liberacion dependiente del programa
};

inline const Voice& voiceFor (int m)
{
    static const Voice v[numModels] = {
        //  knee  atk    rel   rms   sat   even  slowA  slowR  depth
        {   6.0f, 1.0f,  1.0f, 5.0f, 0.6f, 0.3f,   0.0f, 1.0f, 0.0f  },  // VCA
        {   1.5f, 0.08f, 0.6f, 0.0f, 1.5f, 0.45f, 40.0f, 3.0f, 0.5f  },  // FET
        {  12.0f, 2.5f,  1.4f, 10.f, 0.7f, 0.8f, 250.0f, 8.0f, 0.7f  },  // Optical
        {  10.0f, 1.6f,  1.8f, 3.0f, 1.1f, 1.2f, 120.0f, 4.0f, 0.55f },  // Tube
    };
    return v[std::clamp (m, 0, (int) numModels - 1)];
}

inline float dbToGain (float db) { return std::exp (db * 0.11512925f); }
inline float gainToDb (float g)  { return 8.6858896f * std::log (std::max (g, 1.0e-9f)); }

// Curva estatica: devuelve la reduccion de ganancia (dB, positiva)
inline float staticReduction (float levelDb, float thr, float ratio, int model, bool limit)
{
    const float knee = limit ? 1.0f : voiceFor (model).kneeDb;
    const float over = levelDb - thr;
    float r = limit ? 20.0f : ratio;

    if (model == Tube && ! limit)       // vari-mu: el ratio crece con el exceso
        r = 1.0f + (r - 1.0f) * (0.35f + 0.65f * std::max (over, 0.0f) / (std::max (over, 0.0f) + 8.0f));

    const float slope = 1.0f - 1.0f / std::max (r, 1.0f);
    if (2.0f * over <= -knee) return 0.0f;
    if (2.0f * over >=  knee) return slope * over;
    const float x = over + knee * 0.5f;
    return slope * x * x / (2.0f * knee);
}

class CompressorEngine
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate > 0 ? sampleRate : 44100.0;
        smoothCoeff = coeff (15.0f);
        dcR = (float) std::exp (-2.0 * 3.14159265358979 * 8.0 / fs);
        lastHpf = -1.0f;
        updateCoefficients();
        reset();
    }

    void reset()
    {
        for (auto& c : ch) c = {};
        snap = true;
    }

    void setSettings (const Settings& s) { set = s; updateCoefficients(); }

    // right puede ser nullptr (mono)
    void process (float* left, float* right, int numSamples, Meters& m)
    {
        float* data[2] = { left, right };
        const int n = right != nullptr ? 2 : 1;
        const Voice& v = voiceFor (set.model);
        if (snap) { cur = tgt; snap = false; }

        for (int i = 0; i < numSamples; ++i)
        {
            smooth (cur.inGain, tgt.inGain);   smooth (cur.outGain, tgt.outGain);
            smooth (cur.mix, tgt.mix);         smooth (cur.sat, tgt.sat);
            smooth (cur.g, tgt.g);             smooth (cur.bias, tgt.bias);
            smooth (cur.thr, tgt.thr);         smooth (cur.ratio, tgt.ratio);

            float dry[2] = {}, x[2] = {}, power[2] = {};
            for (int c = 0; c < n; ++c)
            {
                dry[c] = data[c][i];
                if (! std::isfinite (dry[c])) dry[c] = 0.0f;
                x[c] = dry[c] * cur.inGain;
                m.inPower += x[c] * x[c];

                const float sc = hpfOn ? highPass (ch[c], x[c]) : x[c];
                float p = sc * sc;
                if (rmsCoeff > 0.0f)   // RMS (x2 para que un seno marque su pico)
                {
                    ch[c].rms = p + rmsCoeff * (ch[c].rms - p) + 1.0e-18f;
                    p = 2.0f * ch[c].rms;
                }
                power[c] = p;
            }

            if (set.link && n == 2) power[0] = power[1] = std::max (power[0], power[1]);

            float gr[2] = {};
            for (int c = 0; c < n; ++c)
            {
                if (c == 1 && set.link) { gr[1] = gr[0]; ch[1].fast = ch[0].fast; ch[1].slow = ch[0].slow; break; }
                const float level = 0.5f * gainToDb (power[c]);
                const float want = staticReduction (level, cur.thr, cur.ratio, set.model, set.limit);

                auto& s = ch[c];
                s.fast = want + (want > s.fast ? atk : rel) * (s.fast - want);
                if (v.slowDepth > 0.0f)
                {
                    const float slowWant = want * v.slowDepth;
                    s.slow = slowWant + (slowWant > s.slow ? slowAtk : slowRel) * (s.slow - slowWant);
                }
                else s.slow *= rel;
                if (s.fast < 1.0e-6f) s.fast = 0.0f;
                if (s.slow < 1.0e-6f) s.slow = 0.0f;
                gr[c] = std::max (s.fast, s.slow);
            }

            for (int c = 0; c < n; ++c)
            {
                m.maxGrDb = std::max (m.maxGrDb, gr[c]);
                float wet = x[c] * dbToGain (-gr[c]);

                // Saturacion con ganancia unitaria en senal pequena
                const float t0 = std::tanh (cur.bias);
                const float shaped = (std::tanh (cur.g * wet + cur.bias) - t0) / (cur.g * (1.0f - t0 * t0));
                auto& s = ch[c];
                const float blocked = shaped - s.dcX + dcR * s.dcY + 1.0e-18f;
                s.dcX = shaped; s.dcY = blocked - 1.0e-18f;
                wet += cur.sat * (blocked - wet);

                const float y = (dry[c] + cur.mix * (wet * cur.outGain - dry[c]));
                data[c][i] = y;
                m.outPower += y * y;
            }
        }
    }

private:
    struct Channel { float fast = 0, slow = 0, rms = 0, dcX = 0, dcY = 0, z1 = 0, z2 = 0; };
    struct Smoothed { float inGain = 1, outGain = 1, mix = 1, sat = 0, g = 1, bias = 0, thr = -18, ratio = 4; };

    float coeff (float ms) const { return ms <= 0 ? 0.0f : (float) std::exp (-1.0 / (0.001 * ms * fs)); }
    void smooth (float& c, float t) const { c = t + smoothCoeff * (c - t); }

    float highPass (Channel& c, float in) const
    {
        const float out = b0 * in + c.z1;
        c.z1 = -2.0f * b0 * in - a1 * out + c.z2;
        c.z2 = b0 * in - a2 * out;
        return out;
    }

    void updateCoefficients()
    {
        const Voice& v = voiceFor (set.model);
        atk = coeff (std::max (0.02f, set.attackMs * v.attackScale));
        rel = coeff (set.releaseMs * v.releaseScale);
        slowAtk = coeff (v.slowAttackMs);
        slowRel = coeff (set.releaseMs * v.slowReleaseMul);
        rmsCoeff = coeff (v.rmsMs);

        hpfOn = set.scHpfHz > 21.0f;
        if (hpfOn && std::abs (set.scHpfHz - lastHpf) > 0.001f)
        {
            lastHpf = set.scHpfHz;
            const double w = 2.0 * 3.14159265358979 * set.scHpfHz / fs;
            const double cw = std::cos (w), alpha = std::sin (w) / 1.41421356, a0 = 1.0 + alpha;
            b0 = (float) ((1.0 + cw) * 0.5 / a0);
            a1 = (float) (-2.0 * cw / a0);
            a2 = (float) ((1.0 - alpha) / a0);
        }

        tgt.inGain = dbToGain (set.inputDb);
        const float makeup = set.autoGain
            ? 0.6f * staticReduction (-8.0f, set.thresholdDb, set.ratio, set.model, set.limit) : 0.0f;
        tgt.outGain = dbToGain (set.outputDb + makeup);
        tgt.mix = set.mix;
        tgt.sat = set.saturation ? 1.0f : 0.0f;
        tgt.g = 0.15f + set.drive * 3.5f * v.satGain;
        tgt.bias = std::min (0.9f, set.character * v.evenAmount * 0.7f);
        tgt.thr = set.thresholdDb;
        tgt.ratio = set.ratio;
    }

    Settings set;
    Smoothed cur, tgt;
    Channel ch[2];
    double fs = 44100.0;
    float smoothCoeff = 0, atk = 0, rel = 0, slowAtk = 0, slowRel = 0, rmsCoeff = 0, dcR = 0.999f;
    float b0 = 1, a1 = 0, a2 = 0, lastHpf = -1;
    bool hpfOn = false, snap = true;
};

// Control de picos: transparente bajo -1.5 dBFS, nunca supera -0.3 dBFS
inline float safeClip (float x)
{
    constexpr float knee = 0.8414f, ceil = 0.9661f;
    const float a = std::abs (x);
    if (a <= knee) return x;
    return std::copysign (knee + (ceil - knee) * std::tanh ((a - knee) / (ceil - knee)), x);
}
}
