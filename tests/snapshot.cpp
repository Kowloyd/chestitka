// Renders the editor to PNG at several zoom levels (dev tool, -DCESTITKA_PLUGIN_TESTS=ON).
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
using namespace juce;
int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI init;
    CestitkaProcessor proc;
    proc.prepareToPlay (48000.0, 256);
    proc.presets->load (12); // "Kristal": dense, pitched grains
    // feed a few seconds of plucks so the grain view has something to show
    AudioBuffer<float> buf (2, 256); MidiBuffer midi;
    for (int b = 0; b < 48000 * 3 / 256; ++b)
    {
        for (int i = 0; i < 256; ++i)
        {
            const int n = b * 256 + i; const double t = (n % 24000) / 48000.0;
            const float v = (float) (0.3 * std::sin (2 * MathConstants<double>::pi * (196.0 + 98.0 * ((n / 24000) % 3)) * t) * std::exp (-t * 5.0));
            buf.setSample (0, i, v); buf.setSample (1, i, v);
        }
        midi.clear();
        proc.processBlock (buf, midi);
    }
    const File out (argc > 1 ? argv[1] : "/tmp");
    for (float z : { 1.0f, 0.5f, 1.5f })
    {
        proc.zoom = z;
        std::unique_ptr<AudioProcessorEditor> ed (proc.createEditor());
        ed->setVisible (true);

        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        PNGImageFormat png; out.getChildFile ("gui_" + String (roundToInt (z * 100)) + ".png").deleteFile();
        FileOutputStream fos (out.getChildFile ("gui_" + String (roundToInt (z * 100)) + ".png")); png.writeImageToStream (img, fos);
        std::printf ("zoom %.0f%% -> %dx%d\n", z * 100, img.getWidth(), img.getHeight());
    }
    // learn state picture
    proc.zoom = 1.0f;
    proc.midi.map[(size_t) proc.learnIndexOf (ParamID::feedback)] = MidiControl::pack (0, 1, 21);
    proc.midi.learnIndex = proc.learnIndexOf (ParamID::tone);
    std::unique_ptr<AudioProcessorEditor> ed (proc.createEditor());
    ed->setVisible (true);

    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
    PNGImageFormat png; out.getChildFile ("gui_learn.png").deleteFile();
    FileOutputStream fos (out.getChildFile ("gui_learn.png")); png.writeImageToStream (img, fos);
    proc.midi.clearAll(); proc.midi.learnIndex = -1; proc.saveGlobalSettings();
    return 0;
}
