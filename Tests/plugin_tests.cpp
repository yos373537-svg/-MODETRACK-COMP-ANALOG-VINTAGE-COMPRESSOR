#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cstdio>

static int failures = 0;
#define CHECK(c, msg) do { if (! (c)) { ++failures; std::printf ("FALLO: %s\n", msg); } } while (0)

static void set (ModeTrackProcessor& p, const char* id, float v)
{
    auto* x = p.apvts.getParameter (id); x->setValueNotifyingHost (x->convertTo0to1 (v));
}
static float get (ModeTrackProcessor& p, const char* id) { return p.apvts.getRawParameterValue (id)->load(); }

int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    juce::MidiBuffer midi;
    juce::Random rnd (1);

    for (double fs : { 44100.0, 48000.0, 88200.0, 96000.0 })
        for (int os = 0; os < 3; ++os)
        {
            ModeTrackProcessor p;
            set (p, "oversampling", (float) os);
            p.prepareToPlay (fs, 256);
            double ms = 0; int frames = 0;
            for (int b = 0; b < 800; ++b)
            {
                const int n = b % 97 == 0 ? 1000 : 1 + rnd.nextInt (256);  // incluye bloques sobredimensionados
                juce::AudioBuffer<float> buf (2, n);
                for (int c = 0; c < 2; ++c) for (int i = 0; i < n; ++i) buf.setSample (c, i, rnd.nextFloat() * 2 - 1);
                if (b % 50 == 0) { set (p, "model", (float) rnd.nextInt (4)); set (p, "drive", rnd.nextFloat() * 100); }
                if (b == 400) set (p, "bypass", 1);
                if (b == 450) set (p, "bypass", 0);
                const double t = juce::Time::getMillisecondCounterHiRes();
                p.processBlock (buf, midi);
                ms += juce::Time::getMillisecondCounterHiRes() - t; frames += n;
                CHECK (std::isfinite (buf.getMagnitude (0, n)) && buf.getMagnitude (0, n) < 8.0f, "salida inestable");
            }
            std::printf ("%6.0f Hz  OS %dx  CPU %.2f%% de un nucleo\n", fs, 1 << os, 100.0 * ms / (1000.0 * frames / fs));

            // Bypass real: identico a la entrada retrasada por la latencia declarada
            set (p, "bypass", 1); p.prepareToPlay (fs, 512);
            const int lat = p.getLatencySamples();
            juce::AudioBuffer<float> b (2, 512); b.clear(); b.setSample (0, 0, 0.5f);
            p.processBlock (b, midi);
            CHECK (std::abs (b.getSample (0, lat) - 0.5f) < 1.0e-6f, "bypass no es exacto");
        }

    ModeTrackProcessor a;
    a.prepareToPlay (48000, 512);
    for (int i = 0; i < mt::numPresets; ++i)
    {
        a.setCurrentProgram (i);
        CHECK (std::abs (get (a, "threshold") - mt::factoryPresets[i].threshold) < 0.02f, "preset no aplicado");
    }
    a.setCurrentProgram (8);
    juce::MemoryBlock state; a.getStateInformation (state);
    ModeTrackProcessor b; b.setStateInformation (state.getData(), (int) state.getSize());
    CHECK (std::abs (get (b, "ratio") - 12.0f) < 0.02f, "estado no restaurado");

    const auto file = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("t.mtpreset");
    CHECK (a.savePreset (file), "guardar");
    set (a, "ratio", 2); CHECK (a.loadPreset (file) && std::abs (get (a, "ratio") - 12.0f) < 0.02f, "cargar");

    set (a, "threshold", -10); a.switchAB(); set (a, "threshold", -33); a.switchAB();
    CHECK (std::abs (get (a, "threshold") + 10) < 0.02f, "A/B (A)");
    a.switchAB(); CHECK (std::abs (get (a, "threshold") + 33) < 0.02f, "A/B (B)");

    auto pump = [] (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); };
    a.undo.clearUndoHistory(); pump (600);
    a.undo.beginNewTransaction(); set (a, "mix", 40); pump (700);
    CHECK (a.undo.undo() && std::abs (get (a, "mix") - 100) < 0.02f, "undo");
    CHECK (a.undo.redo() && std::abs (get (a, "mix") - 40) < 0.02f, "redo");

    a.setCurrentProgram (0);
    for (int w : { 630, 900, 1800 })
    {
        a.editorWidth = w;
        std::unique_ptr<juce::AudioProcessorEditor> e (a.createEditor());
        CHECK (e->getWidth() == w, "tamano del editor");
        juce::AudioBuffer<float> buf (2, 512);
        for (int k = 0; k < 40; ++k)
        {
            for (int c = 0; c < 2; ++c) for (int i = 0; i < 512; ++i) buf.setSample (c, i, 0.5f * std::sin ((float) i * 0.13f));
            a.processBlock (buf, midi); pump (25);
        }
        auto img = e->createComponentSnapshot (e->getLocalBounds());
        juce::File f ("/home/claude/shot_" + juce::String (w) + ".png"); f.deleteFile();
        juce::FileOutputStream out (f); juce::PNGImageFormat().writeImageToStream (img, out);
    }

    std::printf (failures ? "%d FALLOS\n" : "Plugin: todo correcto\n", failures);
    return failures != 0;
}
