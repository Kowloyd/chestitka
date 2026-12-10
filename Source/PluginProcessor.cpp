#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;

//==============================================================================
const StringArray& Choices::modes()
{
    static const StringArray s { "Random", "Density", "LFO", "Random Pitch",
                                 "Reverse", "Detune", "Pitch Density", "Pitch LFO" };
    return s;
}

const StringArray& Choices::modesShort()
{
    static const StringArray s { "RND", "DENS", "LFO", "R.PIT", "REV", "DET", "P.DEN", "P.LFO" };
    return s;
}

const StringArray& Choices::quant()
{
    static const StringArray s { "Free", "Semitones", "Octaves", "Oct + 5th", "Major", "Minor Pent.", "Intervals" };
    return s;
}

const StringArray& Choices::fbTypes()
{
    static const StringArray s { "Reprocess", "Post", "Ping-Pong", "Grain Repeat" };
    return s;
}

const StringArray& Choices::divisions()
{
    static const StringArray s { "1/32", "1/16T", "1/16", "1/8T", "1/16.", "1/8", "1/4T",
                                 "1/8.", "1/4", "1/2T", "1/4.", "1/2", "1/2.", "1/1" };
    return s;
}

double Choices::divisionInQuarters (int i)
{
    static const double q[] { 0.125, 1.0 / 6.0, 0.25, 1.0 / 3.0, 0.375, 0.5, 2.0 / 3.0,
                              0.75, 1.0, 4.0 / 3.0, 1.5, 2.0, 3.0, 4.0 };
    return q[jlimit (0, 13, i)];
}

//==============================================================================
static String pct (float v, int) { return String (roundToInt (v * 100.0f)) + " %"; }

AudioProcessorValueTreeState::ParameterLayout CestitkaProcessor::createLayout()
{
    using P  = AudioParameterFloat;
    using C  = AudioParameterChoice;
    using B  = AudioParameterBool;
    using A  = AudioParameterFloatAttributes;

    std::vector<std::unique_ptr<RangedAudioParameter>> p;

    p.push_back (std::make_unique<P> (ParameterID { ParamID::delay, 1 }, "Delay",
        NormalisableRange<float> (1.0f, 2500.0f, 0.0f, 0.35f), 450.0f,
        A().withLabel ("ms").withStringFromValueFunction ([] (float v, int)
            { return v < 1000.0f ? String (roundToInt (v)) + " ms" : String (v / 1000.0f, 2) + " s"; })));

    p.push_back (std::make_unique<C> (ParameterID { ParamID::division, 1 }, "Delay Division", Choices::divisions(), 8));
    p.push_back (std::make_unique<B> (ParameterID { ParamID::sync, 1 }, "Tempo Sync", false));

    p.push_back (std::make_unique<P> (ParameterID { ParamID::grain, 1 }, "Grain Size",
        NormalisableRange<float> (5.0f, 500.0f, 0.0f, 0.4f), 100.0f,
        A().withLabel ("ms").withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v)) + " ms"; })));

    p.push_back (std::make_unique<P> (ParameterID { ParamID::density, 1 }, "Density",
        NormalisableRange<float> (0.5f, 80.0f, 0.0f, 0.4f), 14.0f,
        A().withLabel ("Hz").withStringFromValueFunction ([] (float v, int) { return String (v, v < 10.0f ? 1 : 0) + " /s"; })));

    p.push_back (std::make_unique<P> (ParameterID { ParamID::pitch, 1 }, "Pitch",
        NormalisableRange<float> (-12.0f, 12.0f, 0.01f), 0.0f,
        A().withLabel ("st").withStringFromValueFunction ([] (float v, int)
            { return (v > 0.005f ? "+" : "") + String (v, 1) + " st"; })));

    p.push_back (std::make_unique<P> (ParameterID { ParamID::mod, 1 }, "Mod",
        NormalisableRange<float> (0.0f, 1.0f), 0.5f, A().withStringFromValueFunction (pct)));

    p.push_back (std::make_unique<P> (ParameterID { ParamID::feedback, 1 }, "Feedback",
        NormalisableRange<float> (0.0f, 1.0f), 0.35f, A().withStringFromValueFunction (pct)));

    p.push_back (std::make_unique<P> (ParameterID { ParamID::tone, 1 }, "Tone",
        NormalisableRange<float> (300.0f, 20000.0f, 0.0f, 0.3f), 7000.0f,
        A().withLabel ("Hz").withStringFromValueFunction ([] (float v, int)
            { return v < 1000.0f ? String (roundToInt (v)) + " Hz" : String (v / 1000.0f, 1) + " kHz"; })));

    p.push_back (std::make_unique<P> (ParameterID { ParamID::blend, 1 }, "Blend",
        NormalisableRange<float> (0.0f, 1.0f), 0.5f, A().withStringFromValueFunction (pct)));

    p.push_back (std::make_unique<P> (ParameterID { ParamID::spread, 1 }, "Spread",
        NormalisableRange<float> (0.0f, 1.0f), 0.5f, A().withStringFromValueFunction (pct)));

    p.push_back (std::make_unique<C> (ParameterID { ParamID::mode, 1 }, "Mode", Choices::modes(), 1));
    p.push_back (std::make_unique<C> (ParameterID { ParamID::quant, 1 }, "Quantize", Choices::quant(), 1));
    p.push_back (std::make_unique<C> (ParameterID { ParamID::fbType, 1 }, "Feedback Type", Choices::fbTypes(), 0));
    p.push_back (std::make_unique<B> (ParameterID { ParamID::freeze, 1 }, "Freeze", false));
    p.push_back (std::make_unique<B> (ParameterID { ParamID::bypass, 1 }, "Bypass", false));

    return { p.begin(), p.end() };
}

//==============================================================================
CestitkaProcessor::CestitkaProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  AudioChannelSet::stereo(), true)
                        .withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "CESTITKA", createLayout())
{
    auto get = [this] (const char* id) { return apvts.getRawParameterValue (id); };
    raw.delay = get (ParamID::delay);     raw.division = get (ParamID::division); raw.sync = get (ParamID::sync);
    raw.grain = get (ParamID::grain);     raw.density = get (ParamID::density);   raw.pitch = get (ParamID::pitch);
    raw.mod = get (ParamID::mod);         raw.feedback = get (ParamID::feedback); raw.tone = get (ParamID::tone);
    raw.blend = get (ParamID::blend);     raw.spread = get (ParamID::spread);     raw.mode = get (ParamID::mode);
    raw.quant = get (ParamID::quant);     raw.fbType = get (ParamID::fbType);     raw.freeze = get (ParamID::freeze);
    raw.bypass = get (ParamID::bypass);
}

bool CestitkaProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    const auto in  = layouts.getMainInputChannelSet();
    if (out != AudioChannelSet::stereo() && out != AudioChannelSet::mono()) return false;
    if (in  != AudioChannelSet::stereo() && in  != AudioChannelSet::mono()) return false;
    // mono-in → stereo-out is allowed (guitar into a stereo granular cloud)
    return ! (in == AudioChannelSet::stereo() && out == AudioChannelSet::mono());
}

void CestitkaProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, samplesPerBlock);
    wetBuffer.setSize (2, samplesPerBlock, false, true, true);
    inBuffer.setSize (2, samplesPerBlock, false, true, true);

    for (auto* s : { &dryGain, &wetGain, &bypassMix })
        s->reset (sampleRate, 0.03);

    bypassMix.setCurrentAndTargetValue (raw.bypass->load() > 0.5f ? 1.0f : 0.0f);
}

double CestitkaProcessor::currentDelaySamples (double sampleRate)
{
    if (raw.sync->load() > 0.5f)
    {
        double bpm = 120.0;
        if (auto* ph = getPlayHead())
            if (auto pos = ph->getPosition())
                if (auto b = pos->getBpm())
                    bpm = jlimit (20.0, 400.0, *b);
        hostBpm.store (bpm);
        const double seconds = Choices::divisionInQuarters ((int) raw.division->load()) * 60.0 / bpm;
        return jmin (seconds, cestitka::GranularEngine::maxDelaySeconds) * sampleRate;
    }
    return raw.delay->load() * 0.001 * sampleRate;
}

void CestitkaProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int numIn  = getTotalNumInputChannels();
    const int numOut = getTotalNumOutputChannels();
    const double sr = getSampleRate();

    if (wetBuffer.getNumSamples() < n)            // host sent a bigger block than promised
    {
        wetBuffer.setSize (2, n, false, false, true);
        inBuffer.setSize (2, n, false, false, true);
    }

    // ---- parameters → engine (once per block; grains read them at spawn time)
    cestitka::EngineParams p;
    p.delaySamples = currentDelaySamples (sr);
    p.grainMs      = raw.grain->load();
    p.densityHz    = raw.density->load();
    p.pitchSemis   = raw.pitch->load();
    p.mod          = raw.mod->load();
    p.feedback     = raw.feedback->load();
    p.toneHz       = raw.tone->load();
    p.spread       = raw.spread->load();
    p.mode         = (cestitka::Mode) (int) raw.mode->load();
    p.quantize     = (cestitka::Quantize) (int) raw.quant->load();
    p.fbType       = (cestitka::FeedbackType) (int) raw.fbType->load();
    p.freeze       = raw.freeze->load() > 0.5f;
    engine.setParams (p);

    // equal-power blend: loudness stays even across the knob and dry + wet
    // never stack up to +6 dB (which would clip the output)
    const float b = raw.blend->load();
    dryGain.setTargetValue (std::cos (b * MathConstants<float>::halfPi));
    wetGain.setTargetValue (std::sin (b * MathConstants<float>::halfPi));
    bypassMix.setTargetValue (raw.bypass->load() > 0.5f ? 1.0f : 0.0f);

    // ---- input (mono → both channels)
    const float* inL = buffer.getReadPointer (0);
    const float* inR = numIn > 1 ? buffer.getReadPointer (1) : inL;

    // ---- engine input: fades to silence when bypassed (trails keep ringing)
    float* eL = inBuffer.getWritePointer (0);
    float* eR = inBuffer.getWritePointer (1);
    {
        auto bm = bypassMix; // copy for a read-ahead of the ramp
        for (int i = 0; i < n; ++i)
        {
            const float g = 1.0f - bm.getNextValue();
            eL[i] = inL[i] * g;
            eR[i] = inR[i] * g;
        }
    }

    float* wL = wetBuffer.getWritePointer (0);
    float* wR = wetBuffer.getWritePointer (1);
    engine.process (eL, eR, wL, wR, n);
    grainTicks.store (engine.spawnCount(), std::memory_order_relaxed);

    // ---- mix
    for (int i = 0; i < n; ++i)
    {
        const float byp = bypassMix.getNextValue();
        const float dg  = dryGain.getNextValue() * (1.0f - byp) + byp; // bypassed → dry at unity
        const float wg  = wetGain.getNextValue();
        const float dl  = inL[i], dr = inR[i];

        const float outL = dl * dg + wL[i] * wg;
        const float outR = dr * dg + wR[i] * wg;

        if (numOut > 1)
        {
            buffer.setSample (0, i, outL);
            buffer.setSample (1, i, outR);
        }
        else
        {
            buffer.setSample (0, i, 0.5f * (outL + outR));
        }
    }

    for (int ch = jmax (2, numIn); ch < numOut; ++ch)
        buffer.clear (ch, 0, n);
}

AudioProcessorParameter* CestitkaProcessor::getBypassParameter() const
{
    return apvts.getParameter (ParamID::bypass);
}

//==============================================================================
namespace
{
    struct Preset
    {
        const char* name;
        int mode; float delay, grain, density, pitch, mod, feedback, tone, blend, spread;
        int quant, fbType;
    };

    // Factory presets. Names are UTF-8.
    const Preset presets[] =
    {
        //  name                          mode delay  grain dens  pitch mod   fb    tone    blend spread q  fb
        { "Init",                          1,  450,   100,  14,    0,  0.5f, 0.35f, 7000,  0.5f, 0.5f, 1, 0 },
        { "Oblak",                         0,  650,   150,  18,    0,  0.85f,0.45f, 6000,  0.5f, 0.9f, 1, 0 },
        { "Talasi",                        2,  900,   130,  16,    0,  0.30f,0.40f, 5500,  0.45f,0.6f, 1, 2 },
        { "Svjetlucanje",                  3,  420,    90,  22,   12,  0.55f,0.55f, 9000,  0.45f,0.8f, 2, 0 },
        { "Unazad",                        4,  700,   260,   7,    0,  0.20f,0.40f, 6500,  0.5f, 0.5f, 1, 1 },
        { "Hor",                           5,   18,    70,  30,    0,  0.55f,0.10f, 12000, 0.45f,0.7f, 0, 0 },
        { "Oktava gore",                   6,    0,    70,  40,   12,  0.0f, 0.0f,  12000, 0.5f, 0.2f, 1, 0 },
        { "Oktava dolje",                  6,    0,    90,  35,  -12,  0.0f, 0.0f,  9000,  0.5f, 0.2f, 1, 0 },
        { "Arpe\xc4\x91o",                 7,  260,    90,  16,   12,  0.40f,0.40f, 8000,  0.5f, 0.6f, 4, 2 },
        { "Mucanje",                       1,  120,    45,  10,    0,  0.0f, 0.70f, 7000,  0.5f, 0.4f, 1, 3 },
        { "Shimmer",                       6,  350,   110,  25,   12,  0.25f,0.65f, 8500,  0.4f, 0.8f, 2, 0 },
    };
}

int CestitkaProcessor::getNumPrograms() { return (int) std::size (presets); }

const String CestitkaProcessor::getProgramName (int i)
{
    return isPositiveAndBelow (i, getNumPrograms()) ? String::fromUTF8 (presets[i].name) : String();
}

void CestitkaProcessor::setCurrentProgram (int i)
{
    if (! isPositiveAndBelow (i, getNumPrograms())) return;
    currentProgram = i;
    const auto& pr = presets[i];

    auto set = [this] (const char* id, float value)
    {
        if (auto* prm = apvts.getParameter (id))
            prm->setValueNotifyingHost (prm->convertTo0to1 (value));
    };

    set (ParamID::mode, (float) pr.mode);
    set (ParamID::delay, pr.delay < 1.0f ? 1.0f : pr.delay);
    set (ParamID::grain, pr.grain);
    set (ParamID::density, pr.density);
    set (ParamID::pitch, pr.pitch);
    set (ParamID::mod, pr.mod);
    set (ParamID::feedback, pr.feedback);
    set (ParamID::tone, pr.tone);
    set (ParamID::blend, pr.blend);
    set (ParamID::spread, pr.spread);
    set (ParamID::quant, (float) pr.quant);
    set (ParamID::fbType, (float) pr.fbType);
    set (ParamID::sync, 0.0f);
    set (ParamID::freeze, 0.0f);
}

//==============================================================================
void CestitkaProcessor::getStateInformation (MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("program", currentProgram, nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void CestitkaProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto tree = ValueTree::fromXml (*xml);
            currentProgram = tree.getProperty ("program", 0);
            apvts.replaceState (tree);
        }
}

AudioProcessorEditor* CestitkaProcessor::createEditor() { return new CestitkaEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new CestitkaProcessor(); }
