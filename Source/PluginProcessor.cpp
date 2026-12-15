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

    // v1.4: stereo / mono and the wet filters
    p.push_back (std::make_unique<B> (ParameterID { ParamID::stereo, 2 }, "Stereo", true,
        AudioParameterBoolAttributes().withStringFromValueFunction ([] (bool v, int) { return v ? String ("Stereo") : String ("Mono"); })));

    p.push_back (std::make_unique<P> (ParameterID { ParamID::loCut, 2 }, "Lo Cut",
        NormalisableRange<float> (20.0f, 1000.0f, 0.0f, 0.4f), 20.0f,
        A().withLabel ("Hz").withStringFromValueFunction ([] (float v, int)
            { return v <= 20.5f ? String ("OFF") : String (roundToInt (v)) + " Hz"; })));

    p.push_back (std::make_unique<P> (ParameterID { ParamID::hiCut, 2 }, "Hi Cut",
        NormalisableRange<float> (1000.0f, 20000.0f, 0.0f, 0.4f), 20000.0f,
        A().withLabel ("Hz").withStringFromValueFunction ([] (float v, int)
            { return v >= 19950.0f ? String ("OFF") : (v < 10000.0f ? String (v / 1000.0f, 1) : String (roundToInt (v / 1000.0f))) + " kHz"; })));

    return { p.begin(), p.end() };
}

//==============================================================================
AudioProcessor::BusesProperties CestitkaProcessor::makeBuses (bool withSidechain)
{
    auto b = BusesProperties()
                 .withInput  ("Input",  AudioChannelSet::stereo(), true)
                 .withOutput ("Output", AudioChannelSet::stereo(), true);
    if (withSidechain)
        b = b.withInput ("Sidechain", AudioChannelSet::stereo(), true);
    return b;
}

CestitkaProcessor::CestitkaProcessor (bool withSidechain)
    : AudioProcessor (makeBuses (withSidechain)),
      apvts (*this, nullptr, "CESTITKA", createLayout())
{
    auto get = [this] (const char* id) { return apvts.getRawParameterValue (id); };
    raw.delay = get (ParamID::delay);     raw.division = get (ParamID::division); raw.sync = get (ParamID::sync);
    raw.grain = get (ParamID::grain);     raw.density = get (ParamID::density);   raw.pitch = get (ParamID::pitch);
    raw.mod = get (ParamID::mod);         raw.feedback = get (ParamID::feedback); raw.tone = get (ParamID::tone);
    raw.blend = get (ParamID::blend);     raw.spread = get (ParamID::spread);     raw.mode = get (ParamID::mode);
    raw.quant = get (ParamID::quant);     raw.fbType = get (ParamID::fbType);     raw.freeze = get (ParamID::freeze);
    raw.bypass = get (ParamID::bypass);   raw.stereo = get (ParamID::stereo);
    raw.loCut = get (ParamID::loCut);     raw.hiCut = get (ParamID::hiCut);

    for (int i = 0; i < learnableIDs().size(); ++i)
        learnParams[(size_t) i] = apvts.getParameter (learnableIDs()[i]);

    presets = std::make_unique<PresetManager> (apvts);
    presets->onPresetLoaded = [this] { updateHostDisplay (ChangeDetails().withProgramChanged (true)); };
    loadGlobalSettings();
    startTimerHz (20);
}

CestitkaProcessor::~CestitkaProcessor()
{
    stopTimer();
}

const StringArray& CestitkaProcessor::learnableIDs()
{
    static const StringArray ids { ParamID::delay, ParamID::division, ParamID::sync, ParamID::grain,
                                   ParamID::density, ParamID::pitch, ParamID::mod, ParamID::feedback,
                                   ParamID::tone, ParamID::blend, ParamID::spread, ParamID::mode,
                                   ParamID::quant, ParamID::fbType, ParamID::freeze, ParamID::bypass,
                                   ParamID::stereo, ParamID::loCut, ParamID::hiCut };
    return ids;
}

//==============================================================================
// MIDI
//==============================================================================
void CestitkaProcessor::setParamFromMidi (int index, float norm)
{
    auto* p = learnParams[(size_t) index];
    if (p == nullptr) return;
    if (auto* c = dynamic_cast<AudioParameterChoice*> (p))
        norm = c->convertTo0to1 ((float) roundToInt (norm * (float) (c->choices.size() - 1)));
    else if (dynamic_cast<AudioParameterBool*> (p) != nullptr)
        norm = norm >= 0.5f ? 1.0f : 0.0f;
    if (std::abs (p->getValue() - norm) > 1.0e-6f)
        p->setValueNotifyingHost (norm);
    movedByMidi[(size_t) index] = true;
}

void CestitkaProcessor::handleMidi (MidiBuffer& midiMessages)
{
    midiOut.clear();
    movedByMidi.fill (false);
    if (resetMidiFeedback.exchange (false))
        midi.lastSent.fill (-1);
    const int numLearn = learnableIDs().size();

    for (const auto meta : midiMessages)
    {
        const auto msg = meta.getMessage();
        midi.inCount.fetch_add (1, std::memory_order_relaxed);

        if (midi.thru.load())
            midiOut.addEvent (msg, meta.samplePosition);

        const int ch = msg.getChannel();
        const bool isCC   = msg.isController();
        const bool isNote = msg.isNoteOn();

        // ---- MIDI learn: the next CC / note is assigned to the waiting control
        const int learn = midi.learnIndex.load();
        if (learn >= 0 && (isCC || isNote))
        {
            midi.assign (learn, MidiControl::pack (isCC ? MidiControl::CC : MidiControl::Note, ch,
                                                   isCC ? msg.getControllerNumber() : msg.getNoteNumber()));
            midi.learnIndex = -1;
            midi.lastSent[(size_t) learn] = -1;
            continue;
        }

        if (isCC || isNote)
        {
            const int key = MidiControl::pack (isCC ? MidiControl::CC : MidiControl::Note, ch,
                                               isCC ? msg.getControllerNumber() : msg.getNoteNumber());
            for (int i = 0; i < numLearn; ++i)
            {
                if (midi.map[(size_t) i].load() != key) continue;
                if (isCC)
                {
                    setParamFromMidi (i, (float) msg.getControllerValue() / 127.0f);
                }
                else if (auto* p = learnParams[(size_t) i])
                {
                    if (dynamic_cast<AudioParameterBool*> (p) != nullptr)
                        setParamFromMidi (i, p->getValue() > 0.5f ? 0.0f : 1.0f);  // note toggles a switch
                    else
                        setParamFromMidi (i, (float) msg.getVelocity() / 127.0f);
                }
            }
        }
        else if (msg.isProgramChange() && midi.receiveProgram.load())
        {
            const int pc = midi.programChannel.load();
            if (pc == 0 || pc == ch)
                pendingProgram = msg.getProgramChangeNumber();   // loaded on the message thread
        }
    }

    // ---- MIDI out: CC feedback for learned controls (so controller LEDs / motor faders follow)
    if (midi.sendFeedback.load())
    {
        for (int i = 0; i < numLearn; ++i)
        {
            const int m = midi.map[(size_t) i].load();
            auto* p = learnParams[(size_t) i];
            if (m < 0 || p == nullptr || MidiControl::typeOf (m) != MidiControl::CC) continue;
            const int v = roundToInt (p->getValue() * 127.0f);
            auto& last = midi.lastSent[(size_t) i];
            if (v != last)
            {
                if (! movedByMidi[(size_t) i] && last >= 0)
                    midiOut.addEvent (MidiMessage::controllerEvent (MidiControl::channelOf (m), MidiControl::numberOf (m), v), 0);
                last = v;
            }
        }
    }

    // ---- MIDI out: Program Change when a preset was loaded
    if (midi.sendProgram.load())
    {
        const int prog = presets != nullptr ? presets->programChangedTo.exchange (-1) : -1;
        if (prog >= 0 && prog < 128 && prog != lastProgramSent)
        {
            const int pc = midi.programChannel.load();
            midiOut.addEvent (MidiMessage::programChange (pc == 0 ? 1 : pc, prog), 0);
            lastProgramSent = prog;
        }
        else if (prog >= 0)
            lastProgramSent = prog;
    }

    if (! midiOut.isEmpty())
        midi.outCount.fetch_add (1, std::memory_order_relaxed);

    midiMessages.swapWith (midiOut);
}

void CestitkaProcessor::timerCallback()
{
    const int pc = pendingProgram.exchange (-1);
    if (pc >= 0 && presets != nullptr && pc < presets->numTotal())
    {
        presets->load (pc);
        lastProgramSent = pc;   // don't echo a Program Change we just received
    }

    if (midi.mapChanged.exchange (false))
        saveGlobalSettings();
}

//==============================================================================
// global settings (Documents/fiftyONE3/CHESTITKA/settings.xml)
//==============================================================================
File CestitkaProcessor::globalSettingsFile()
{
    auto dir = File::getSpecialLocation (File::userApplicationDataDirectory)
                   .getChildFile ("fiftyONE3").getChildFile ("CHESTITKA");
    dir.createDirectory();
    return dir.getChildFile ("settings.xml");
}

void CestitkaProcessor::loadGlobalSettings()
{
    if (auto xml = parseXML (globalSettingsFile()))
    {
        zoom = (float) jlimit (0.5, 1.5, xml->getDoubleAttribute ("zoom", 1.0));
        midi.readFrom (xml.get(), learnableIDs());
    }
}

void CestitkaProcessor::saveGlobalSettings()
{
    XmlElement xml ("CHESTITKA_SETTINGS");
    xml.setAttribute ("zoom", (double) zoom.load());
    midi.writeTo (xml, learnableIDs());
    xml.writeTo (globalSettingsFile());
}

void CestitkaProcessor::setZoom (float z)
{
    zoom = jlimit (0.5f, 1.5f, z);
    saveGlobalSettings();
}

bool CestitkaProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    const auto in  = layouts.getMainInputChannelSet();
    if (out != AudioChannelSet::stereo() && out != AudioChannelSet::mono()) return false;
    if (in  != AudioChannelSet::stereo() && in  != AudioChannelSet::mono()) return false;
    // mono-in → stereo-out is allowed (guitar into a stereo granular cloud)
    if (in == AudioChannelSet::stereo() && out == AudioChannelSet::mono()) return false;

    // optional side-chain input: off, mono or stereo
    for (int i = 1; i < layouts.inputBuses.size(); ++i)
    {
        const auto sc = layouts.getChannelSet (true, i);
        if (! sc.isDisabled() && sc != AudioChannelSet::mono() && sc != AudioChannelSet::stereo()) return false;
    }
    return layouts.inputBuses.size() <= 2 && layouts.outputBuses.size() == 1;
}

void CestitkaProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;
    engine.prepare (currentSampleRate, samplesPerBlock);
    wetFilters.prepare (currentSampleRate);
    wetFilters.setCutoffs (raw.loCut->load(), raw.hiCut->load());
    wetFilters.reset();

    // generous sizes so the audio thread never has to allocate
    const int maxBlock = jmax (samplesPerBlock, 8192);
    wetBuffer.setSize (2, maxBlock, false, true, false);
    inBuffer.setSize (2, maxBlock, false, true, false);
    dryBuffer.setSize (2, maxBlock, false, true, false);
    srcBuffer.setSize (2, maxBlock, false, true, false);
    midiOut.ensureSize (8192);

    for (auto* s : { &dryGain, &wetGain, &bypassMix, &monoMix })
        s->reset (currentSampleRate, 0.03);

    bypassMix.setCurrentAndTargetValue (raw.bypass->load() > 0.5f ? 1.0f : 0.0f);
    const float b0 = raw.blend->load();   // start at the real mix: no fade-in on play
    dryGain.setCurrentAndTargetValue (std::cos (b0 * MathConstants<float>::halfPi));
    wetGain.setCurrentAndTargetValue (std::sin (b0 * MathConstants<float>::halfPi));
    monoMix.setCurrentAndTargetValue (raw.stereo->load() > 0.5f ? 0.0f : 1.0f);
}

double CestitkaProcessor::currentDelaySamples (double sampleRate)
{
    if (raw.sync->load() > 0.5f)
    {
        // host tempo, read every block (follows tempo changes and automation);
        // if the host reports none (e.g. stopped in some hosts) keep the last one
        if (auto* ph = getPlayHead())
            if (auto pos = ph->getPosition())
                if (auto b = pos->getBpm())
                    lastBpm = jlimit (20.0, 400.0, *b);
        const double bpm = lastBpm;
        hostBpm.store (bpm);
        const double seconds = Choices::divisionInQuarters ((int) raw.division->load()) * 60.0 / bpm;
        return jmin (seconds, cestitka::GranularEngine::maxDelaySeconds) * sampleRate;
    }
    return raw.delay->load() * 0.001 * sampleRate;
}

void CestitkaProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer& midiMessages)
{
    ScopedNoDenormals noDenormals;
    handleMidi (midiMessages);   // MIDI first, so learned controls act in this block
    const int n = buffer.getNumSamples();
    // buses: main input (+ optional side chain) → main output
    auto mainIn  = getBusBuffer (buffer, true, 0);
    auto mainOut = getBusBuffer (buffer, false, 0);
    const bool hasSide = getBusCount (true) > 1 && getBus (true, 1)->isEnabled()
                         && getBus (true, 1)->getNumberOfChannels() > 0;
    auto side = hasSide ? getBusBuffer (buffer, true, 1) : AudioBuffer<float>();
    const int numIn   = mainIn.getNumChannels();
    const int numSide = hasSide ? side.getNumChannels() : 0;
    const int numOut  = mainOut.getNumChannels();
    const double sr = currentSampleRate;

    if (wetBuffer.getNumSamples() < n)            // host sent a bigger block than promised
    {
        wetBuffer.setSize (2, n, false, false, true);
        inBuffer.setSize (2, n, false, false, true);
        dryBuffer.setSize (2, n, false, false, true);
        srcBuffer.setSize (2, n, false, false, true);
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

    // equal-power blend: loudness stays even across the knob and dry + wet
    // never stack up to +6 dB (which would clip the output)
    const float b = raw.blend->load();
    dryGain.setTargetValue (std::cos (b * MathConstants<float>::halfPi));
    wetGain.setTargetValue (std::sin (b * MathConstants<float>::halfPi));
    bypassMix.setTargetValue (raw.bypass->load() > 0.5f ? 1.0f : 0.0f);

    // a mono bus feeds both channels; main and side-chain inputs are summed
    float* inSumL = srcBuffer.getWritePointer (0);
    float* inSumR = srcBuffer.getWritePointer (1);
    for (int i = 0; i < n; ++i)
    {
        float l = 0.0f, r = 0.0f;
        if (numIn > 0)   { l = mainIn.getSample (0, i); r = numIn > 1 ? mainIn.getSample (1, i) : l; }
        if (numSide > 0) { const float a = side.getSample (0, i); l += a; r += numSide > 1 ? side.getSample (1, i) : a; }
        inSumL[i] = l; inSumR[i] = r;
    }
    const float* srcL = inSumL;
    const float* srcR = inSumR;

    // ---- MONO / STEREO: in mono both channels carry (L + R) / 2, grains sit in
    //      the centre and the output is identical on L and R. Cross-faded.
    monoMix.setTargetValue (raw.stereo->load() > 0.5f ? 0.0f : 1.0f);
    float* dL = dryBuffer.getWritePointer (0);
    float* dR = dryBuffer.getWritePointer (1);
    float* eL = inBuffer.getWritePointer (0);
    float* eR = inBuffer.getWritePointer (1);
    {
        auto mm = monoMix;   // read-ahead copy: the output stage advances the real one
        auto bm = bypassMix;
        for (int i = 0; i < n; ++i)
        {
            const float m = mm.getNextValue();
            const float mid = 0.5f * (srcL[i] + srcR[i]);
            dL[i] = srcL[i] + m * (mid - srcL[i]);
            dR[i] = srcR[i] + m * (mid - srcR[i]);
            const float g = 1.0f - bm.getNextValue();   // engine input fades out when bypassed
            eL[i] = dL[i] * g;
            eR[i] = dR[i] * g;
        }
    }
    p.spread *= (double) (1.0f - monoMix.getTargetValue());   // centred grains in mono
    engine.setParams (p);

    float* wL = wetBuffer.getWritePointer (0);
    float* wR = wetBuffer.getWritePointer (1);
    engine.process (eL, eR, wL, wR, n);

    // ---- LO CUT / HI CUT on the wet signal
    wetFilters.setCutoffs (raw.loCut->load(), raw.hiCut->load());
    wetFilters.process (wL, wR, n);

    grainTicks.store (engine.spawnCount(), std::memory_order_relaxed);

    // grain visualiser: ~60 updates per second are plenty
    displayDecimator += n;
    if (displayDecimator >= (int) (sr / 60.0))
    {
        displayDecimator = 0;
        const int count = engine.snapshot (grainScratch.data(), GrainDisplay::maxGrains);
        for (int i = 0; i < count; ++i)
        {
            auto& it = grainDisplay.items[(size_t) i];
            const auto& g = grainScratch[(size_t) i];
            it.age.store (g.ageSeconds, std::memory_order_relaxed);
            it.semis.store (g.semitones, std::memory_order_relaxed);
            it.amp.store (g.amplitude, std::memory_order_relaxed);
            it.pan.store (g.pan, std::memory_order_relaxed);
            it.reverse.store (g.reverse, std::memory_order_relaxed);
        }
        grainDisplay.count.store (count, std::memory_order_release);
        grainDisplay.frozen.store (p.freeze, std::memory_order_relaxed);
    }

    // ---- mix
    // dry: mono-collapsed in MONO mode, the untouched input when bypassed
    // wet: collapsed to the centre in MONO mode (grains are centred too)
    // (the input was copied to srcBuffer first, so in-place host buffers are safe)
    for (int i = 0; i < n; ++i)
    {
        const float m   = monoMix.getNextValue();
        const float byp = bypassMix.getNextValue();
        const float dg  = dryGain.getNextValue();
        const float wg  = wetGain.getNextValue();
        const float sL  = srcL[i], sR = srcR[i];

        const float wMid = 0.5f * (wL[i] + wR[i]);
        const float wl = wL[i] + m * (wMid - wL[i]);
        const float wr = wR[i] + m * (wMid - wR[i]);

        const float drl = dL[i] * dg + byp * (sL - dL[i] * dg);   // bypassed → original input at unity
        const float drr = dR[i] * dg + byp * (sR - dR[i] * dg);

        const float outL = drl + wl * wg;
        const float outR = drr + wr * wg;

        if (numOut > 1)
        {
            mainOut.setSample (0, i, outL);
            mainOut.setSample (1, i, outR);
        }
        else if (numOut == 1)
        {
            mainOut.setSample (0, i, 0.5f * (outL + outR));
        }
    }

    for (int ch = 2; ch < numOut; ++ch)
        mainOut.clear (ch, 0, n);
}

AudioProcessorParameter* CestitkaProcessor::getBypassParameter() const
{
    return apvts.getParameter (ParamID::bypass);
}

//==============================================================================
// host program list = the 20 factory presets (user presets live in the GUI browser)
int CestitkaProcessor::getNumPrograms()                 { return PresetManager::numFactory(); }
int CestitkaProcessor::getCurrentProgram()              { return jmin (presets->getCurrent(), PresetManager::numFactory() - 1); }
const String CestitkaProcessor::getProgramName (int i)  { return PresetManager::factoryName (i); }

void CestitkaProcessor::setCurrentProgram (int i)
{
    if (! isPositiveAndBelow (i, PresetManager::numFactory())) return;
    if (MessageManager::getInstanceWithoutCreating() != nullptr
        && MessageManager::getInstance()->isThisTheMessageThread())
        presets->load (i);
    else
        pendingProgram = i;
}

//==============================================================================
void CestitkaProcessor::getStateInformation (MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("presetIndex", presets->getCurrent(), nullptr);
    state.setProperty ("presetName", presets->getCurrentName(), nullptr);
    state.setProperty ("presetDirty", presets->isDirty(), nullptr);
    state.setProperty ("zoom", (double) zoom.load(), nullptr);

    if (auto xml = state.createXml())
    {
        midi.writeTo (*xml, learnableIDs());
        copyXmlToBinary (*xml, destData);
    }
}

void CestitkaProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;

    midi.readFrom (xml.get(), learnableIDs());
    if (auto* m = xml->getChildByName ("MIDI"))
        xml->removeChildElement (m, true);   // not part of the parameter tree

    auto tree = ValueTree::fromXml (*xml);
    apvts.replaceState (tree);

    // replaceState skips parameters whose stored value "looks" unchanged; a bool
    // that a host had set to an in-between value (e.g. 0.2) would then not be
    // restored. Push every value explicitly so the state is always exact.
    for (auto* prm : getParameters())
        if (auto* rp = dynamic_cast<RangedAudioParameter*> (prm))
            if (auto* v = apvts.getRawParameterValue (rp->paramID))
            {
                const float norm = rp->convertTo0to1 (v->load());
                if (std::abs (rp->getValue() - norm) > 1.0e-7f)
                    rp->setValueNotifyingHost (norm);
            }
    zoom = (float) jlimit (0.5, 1.5, (double) tree.getProperty ("zoom", (double) zoom.load()));
    presets->restore (tree.getProperty ("presetIndex", 0), tree.getProperty ("presetName", String()),
                      tree.getProperty ("presetDirty", false));
    resetMidiFeedback = true;   // the audio thread owns lastSent
}

AudioProcessorEditor* CestitkaProcessor::createEditor() { return new CestitkaEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new CestitkaProcessor(); }
