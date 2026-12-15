#include "Presets.h"
#include "PluginProcessor.h"

using namespace juce;

namespace
{
    struct Factory
    {
        const char* name;          // UTF-8
        int mode; float delay; int sync, division;
        float grain, density, pitch, mod, feedback, tone, blend, spread;
        int quant, fbType;
        float loCut = 20.0f, hiCut = 20000.0f;   // OFF / OFF
    };

    // mode: 0 Random 1 Density 2 LFO 3 RandomPitch 4 Reverse 5 Detune 6 PitchDensity 7 PitchLFO
    // quant: 0 Free 1 Semi 2 Oct 3 Oct+5 4 Major 5 MinPent 6 Intervals
    // fbType: 0 Reprocess 1 Post 2 PingPong 3 GrainRepeat
    // division: 5 = 1/8, 7 = 1/8., 8 = 1/4
    const Factory factory[] =
    {
        //  name                               mode delay  sy div grain dens  pitch mod   fb    tone    blend spread q  fb
        { "Init",                               1,  450,   0, 8,  100,  14,    0, 0.50f,0.35f,  7000, 0.50f,0.50f, 1, 0 },
        { "Oblak",                              0,  650,   0, 8,  150,  18,    0, 0.85f,0.45f,  6000, 0.50f,0.90f, 1, 0 },
        { "Talasi",                             2,  900,   0, 8,  130,  16,    0, 0.30f,0.40f,  5500, 0.45f,0.60f, 1, 2 },
        { "Svjetlucanje",                       3,  420,   0, 8,   90,  22,   12, 0.55f,0.55f,  9000, 0.45f,0.80f, 2, 0 },
        { "Unazad",                             4,  700,   0, 8,  260,   7,    0, 0.20f,0.40f,  6500, 0.50f,0.50f, 1, 1 },
        { "Hor",                                5,   18,   0, 8,   70,  30,    0, 0.55f,0.10f, 12000, 0.45f,0.70f, 0, 0 },
        { "Oktava gore",                        6,    1,   0, 8,   70,  40,   12, 0.00f,0.00f, 12000, 0.50f,0.20f, 1, 0 },
        { "Oktava dolje",                       6,    1,   0, 8,   90,  35,  -12, 0.00f,0.00f,  9000, 0.50f,0.20f, 1, 0, 60.0f, 20000.0f },
        { "Arpe\xc4\x91o",                      7,  260,   0, 8,   90,  16,   12, 0.40f,0.40f,  8000, 0.50f,0.60f, 4, 2 },
        { "Mucanje",                            1,  120,   0, 8,   45,  10,    0, 0.00f,0.70f,  7000, 0.50f,0.40f, 1, 3, 80.0f, 9000.0f },
        { "Shimmer",                            6,  350,   0, 8,  110,  25,   12, 0.25f,0.65f,  8500, 0.40f,0.80f, 2, 0, 200.0f, 20000.0f },
        { "Ki\xc5\xa1" "a",                     0,  300,   0, 8,   12,  60,    0, 1.00f,0.25f, 10000, 0.40f,1.00f, 1, 0, 250.0f, 12000.0f },
        { "Kristal",                            3,  250,   0, 8,   30,  45,   12, 0.80f,0.35f, 14000, 0.40f,1.00f, 2, 0, 300.0f, 20000.0f },
        { "Duh",                                4,  900,   0, 8,  300,   6,  -12, 0.30f,0.50f,  3500, 0.50f,0.60f, 2, 0, 20.0f, 6000.0f },
        { "Tunel",                              2, 1800,   0, 8,  200,  10,    0, 0.12f,0.80f,  2500, 0.45f,0.50f, 1, 0, 20.0f, 4000.0f },
        { "Leptir",                             5,   30,   0, 8,   90,  24,    0, 1.00f,0.25f,  9000, 0.50f,1.00f, 0, 2 },
        { "Ping-Pong 1/8.",                     1,  450,   1, 7,  120,  16,    0, 0.10f,0.55f,  6000, 0.40f,0.30f, 1, 2 },
        { "Orgulje",                            6,    1,   0, 8,  120,  30,   12, 0.10f,0.55f,  6000, 0.45f,0.50f, 2, 0 },
        { "Dubina",                             6,    1,   0, 8,  140,  25,  -12, 0.15f,0.45f,  4000, 0.50f,0.40f, 2, 0, 20.0f, 5000.0f },
        { "Zvjezdana pra\xc5\xa1ina",           3,  600,   0, 8,   40,  35,   12, 0.65f,0.60f, 11000, 0.40f,1.00f, 3, 2, 150.0f, 20000.0f },
    };

    constexpr const char* fileExtension = ".chestitka";
}

//==============================================================================
PresetManager::PresetManager (AudioProcessorValueTreeState& s) : state (s)
{
    for (auto& id : presetParamIDs())
        state.addParameterListener (id, this);
    currentName = factoryName (0);
    refresh();
}

PresetManager::~PresetManager()
{
    for (auto& id : presetParamIDs())
        state.removeParameterListener (id, this);
}

int PresetManager::numFactory() { return (int) std::size (factory); }

String PresetManager::factoryName (int i)
{
    return isPositiveAndBelow (i, numFactory()) ? String::fromUTF8 (factory[i].name) : String();
}

StringArray PresetManager::presetParamIDs()
{
    // everything except the performance / routing switches (freeze, bypass, mono-stereo)
    return { ParamID::delay, ParamID::division, ParamID::sync, ParamID::grain, ParamID::density,
             ParamID::pitch, ParamID::mod, ParamID::feedback, ParamID::tone, ParamID::blend,
             ParamID::spread, ParamID::mode, ParamID::quant, ParamID::fbType,
             ParamID::loCut, ParamID::hiCut };
}

String PresetManager::getName (int index) const
{
    if (index < numFactory()) return factoryName (index);
    if (isUser (index)) return userFiles[index - numFactory()].getFileNameWithoutExtension();
    return {};
}

File PresetManager::getUserFolder() const
{
    auto dir = File::getSpecialLocation (File::userDocumentsDirectory)
                   .getChildFile ("fiftyONE3").getChildFile ("CHESTITKA").getChildFile ("Presets");
    dir.createDirectory();
    return dir;
}

void PresetManager::refresh()
{
    const auto keepName = isUser (current) ? getName (current) : String();
    userFiles = getUserFolder().findChildFiles (File::findFiles, false, String ("*") + fileExtension);
    std::sort (userFiles.begin(), userFiles.end(), [] (const File& a, const File& b)
               { return a.getFileName().compareNatural (b.getFileName()) < 0; });

    if (keepName.isNotEmpty())
    {
        current = 0;
        for (int i = 0; i < userFiles.size(); ++i)
            if (userFiles[i].getFileNameWithoutExtension() == keepName)
                current = numFactory() + i;
    }
}

bool PresetManager::userPresetExists (const String& name) const
{
    return getUserFolder().getChildFile (File::createLegalFileName (name) + fileExtension).existsAsFile();
}

void PresetManager::applyValues (const std::map<String, float>& values)
{
    loading = true;
    for (auto& [id, v] : values)
        if (auto* p = state.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (v));
    loading = false;
}

void PresetManager::load (int index)
{
    if (! isPositiveAndBelow (index, numTotal())) return;

    // start from the defaults, so presets saved by older versions (without
    // newer parameters such as LO CUT / HI CUT) still load completely
    std::map<String, float> v;
    for (auto& id : presetParamIDs())
        if (auto* p = state.getParameter (id))
            v[id] = p->convertFrom0to1 (p->getDefaultValue());

    if (index < numFactory())
    {
        const auto& f = factory[index];
        v[ParamID::mode] = (float) f.mode;        v[ParamID::delay] = jmax (1.0f, f.delay);
        v[ParamID::sync] = (float) f.sync;        v[ParamID::division] = (float) f.division;
        v[ParamID::grain] = f.grain;              v[ParamID::density] = f.density;
        v[ParamID::pitch] = f.pitch;              v[ParamID::mod] = f.mod;
        v[ParamID::feedback] = f.feedback;        v[ParamID::tone] = f.tone;
        v[ParamID::blend] = f.blend;              v[ParamID::spread] = f.spread;
        v[ParamID::quant] = (float) f.quant;      v[ParamID::fbType] = (float) f.fbType;
        v[ParamID::loCut] = f.loCut;              v[ParamID::hiCut] = f.hiCut;
    }
    else
    {
        auto xml = parseXML (userFiles[index - numFactory()]);
        if (xml == nullptr || ! xml->hasTagName ("CHESTITKA_PRESET")) return;
        for (auto* e : xml->getChildWithTagNameIterator ("PARAM"))
            if (presetParamIDs().contains (e->getStringAttribute ("id")))
                v[e->getStringAttribute ("id")] = (float) e->getDoubleAttribute ("value");
    }

    applyValues (v);
    current = index;
    currentName = getName (index);
    dirty = false;
    programChangedTo = index;
    if (onPresetLoaded) onPresetLoaded();
    if (onChange) onChange();
}

bool PresetManager::saveUser (const String& rawName)
{
    const auto name = File::createLegalFileName (rawName.trim());
    if (name.isEmpty()) return false;

    XmlElement xml ("CHESTITKA_PRESET");
    xml.setAttribute ("name", name);
    xml.setAttribute ("version", 1);
    for (auto& id : presetParamIDs())
        if (auto* p = state.getParameter (id))
        {
            auto* e = xml.createNewChildElement ("PARAM");
            e->setAttribute ("id", id);
            e->setAttribute ("value", (double) p->convertFrom0to1 (p->getValue()));
        }

    const auto file = getUserFolder().getChildFile (name + fileExtension);
    if (! xml.writeTo (file)) return false;

    refresh();
    for (int i = 0; i < userFiles.size(); ++i)
        if (userFiles[i] == file) current = numFactory() + i;
    currentName = name;
    dirty = false;
    lastSavedName = name;
    savedCounter++;
    if (onChange) onChange();
    return true;
}

bool PresetManager::renameUser (int index, const String& rawName)
{
    const auto name = File::createLegalFileName (rawName.trim());
    if (! isUser (index) || name.isEmpty()) return false;
    const auto from = userFiles[index - numFactory()];
    const auto to = getUserFolder().getChildFile (name + fileExtension);
    if (to.existsAsFile() && to != from) return false;

    // keep the name stored inside the file in step with the file name
    if (auto xml = parseXML (from))
    {
        xml->setAttribute ("name", name);
        if (! xml->writeTo (to)) return false;
        if (to != from) from.deleteFile();
    }
    else if (! from.moveFileTo (to)) return false;

    const bool wasCurrent = (index == current);
    refresh();
    if (wasCurrent)
    {
        for (int i = 0; i < userFiles.size(); ++i)
            if (userFiles[i] == to) current = numFactory() + i;
        currentName = name;
    }
    lastSavedName = name;
    if (onChange) onChange();
    return true;
}

bool PresetManager::deleteUser (int index)
{
    if (! isUser (index)) return false;
    const bool ok = userFiles[index - numFactory()].moveToTrash() || userFiles[index - numFactory()].deleteFile();
    if (index == current) { current = 0; currentName = factoryName (0); dirty = true; }
    refresh();
    if (onChange) onChange();
    return ok;
}

void PresetManager::restore (int index, const String& name, bool wasDirty)
{
    refresh();
    current = 0;
    currentName = name.isNotEmpty() ? name : factoryName (0);
    for (int i = 0; i < numTotal(); ++i)
        if (getName (i) == currentName && (i < numFactory()) == (index < numFactory()))
            current = i;
    dirty = wasDirty;
    if (onChange) onChange();
}

// May be called from any thread (GUI, host automation, MIDI on the audio thread):
// it only raises an atomic flag; the GUI shows the "*" on its next timer tick.
void PresetManager::parameterChanged (const String&, float)
{
    if (! loading)
        dirty = true;
}
