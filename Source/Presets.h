#pragma once
namespace mt
{
struct Preset
{
    const char* name;
    float input, threshold, ratio, output, mix, drive;
    int model; bool sat, limit;
    float attack, release, character, schpf;
};

inline constexpr Preset factoryPresets[] = {
//   nombre                 in   thr    ratio out   mix  drv model sat   limit  atk    rel   char  hpf
    { "Vintage Warm",        2, -18.0f, 2.5f, 1.0f, 100, 45, 3, true,  false, 20.0f, 300, 70,  20 },
    { "Analog Glue",         0, -20.0f, 2.0f, 2.0f, 100, 25, 0, true,  false, 30.0f, 200, 40,  60 },
    { "Vocal Smooth",        0, -24.0f, 3.0f, 4.0f, 100, 20, 2, true,  false,  8.0f, 250, 55,  80 },
    { "Punchy Drums",        2, -18.0f, 4.0f, 3.0f, 100, 35, 1, true,  false, 45.0f,  90, 40,  20 },
    { "Bass Control",        0, -22.0f, 5.0f, 3.0f, 100, 30, 2, true,  false, 15.0f, 180, 50,  20 },
    { "Mix Bus Glue",        0, -16.0f, 2.0f, 1.5f, 100, 15, 0, true,  false, 30.0f, 150, 30,  90 },
    { "Master Bus Soft",     0, -12.0f, 1.5f, 0.5f, 100, 10, 3, true,  false, 50.0f, 350, 30,  90 },
    { "Classic Compression", 0, -18.0f, 4.0f, 3.0f, 100, 20, 0, true,  false, 10.0f, 150, 40,  20 },
    { "Heavy Compression",   4, -30.0f,12.0f, 6.0f,  75, 55, 1, true,  false,  3.0f, 100, 45,  40 },
    { "Natural Dynamics",    0, -14.0f, 1.8f, 0.5f, 100,  0, 2, false, false, 25.0f, 220,  0,  40 },
};
inline constexpr int numPresets = (int) (sizeof (factoryPresets) / sizeof (Preset));
}
