#pragma once

#include <JuceHeader.h>
#include "GranularEngine.h"
#include "WetFilters.h"
#include "MidiControl.h"
#include "Presets.h"

#ifndef CESTITKA_SIDECHAIN_INPUT
 #define CESTITKA_SIDECHAIN_INPUT 0
#endif

namespace ParamID
{
    inline constexpr const char* delay    = "delay";
    inline constexpr const char* division = "division";
    inline constexpr const char* sync     = "sync";
    inline constexpr const char* grain    = "grain";
    inline constexpr const char* density  = "density";
    inline constexpr const char* pitch    = "pitch";
    inline constexpr const char* mod      = "mod";
    inline constexpr const char* feedback = "feedback";
    inline constexpr const char* tone     = "tone";
    inline constexpr const char* blend    = "blend";
    inline constexpr const char* spread   = "spread";
    inline constexpr const char* mode     = "mode";
    inline constexpr const char* quant    = "quant";
    inline constexpr const char* fbType   = "fbtype";
    inline constexpr const char* freeze   = "freeze";
    inline constexpr const char* bypass   = "bypass";
    inline constexpr const char* stereo   = "stereo";
    inline constexpr const char* loCut    = "locut";
    inline constexpr const char* hiCut    = "hicut";
}

struct Choices
{
    static const juce::StringArray& modes();
    static const juce::StringArray& modesShort();
    static const juce::StringArray& quant();
    static const juce::StringArray& fbTypes();
    static const juce::StringArray& divisions();
    static double divisionInQuarters (int index);
};

//==============================================================================
class CestitkaProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    /** withSidechain: adds a side-chain input. Used by the "Cestitka MIDI" Audio Unit,
        which Logic loads as a MIDI-controlled effect on an instrument track and feeds
        the guitar through its Side Chain menu. Main and side-chain inputs are summed. */
    explicit CestitkaProcessor (bool withSidechain = CESTITKA_SIDECHAIN_INPUT);
    ~CestitkaProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 12.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorParameter* getBypassParameter() const override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    /** Parameters that can be MIDI-learned, in a fixed order (index = MIDI slot). */
    static const juce::StringArray& learnableIDs();
    int learnIndexOf (const juce::String& paramID) const { return learnableIDs().indexOf (paramID); }

    juce::AudioProcessorValueTreeState apvts;
    MidiControl midi;
    std::unique_ptr<PresetManager> presets;

    // GUI zoom (0.5 .. 1.5), remembered per project and as the default for new instances
    std::atomic<float> zoom { 1.0f };
    void setZoom (float z);

    /** Global settings (zoom, MIDI map, MIDI options) shared by all instances. */
    void saveGlobalSettings();

    // for the GUI
    std::atomic<uint32_t> grainTicks { 0 };

    /** Lock-free copy of the playing grains (written by the audio thread, read by the GUI). */
    struct GrainDisplay
    {
        static constexpr int maxGrains = 96;
        struct Item { std::atomic<float> age { 0 }, semis { 0 }, amp { 0 }, pan { 0 }; std::atomic<bool> reverse { false }; };
        std::array<Item, maxGrains> items;
        std::atomic<int> count { 0 };
        std::atomic<bool> frozen { false };
    } grainDisplay;
    std::atomic<double>   hostBpm { 120.0 };

private:
    static BusesProperties makeBuses (bool withSidechain);
    double currentDelaySamples (double sampleRate);
    void handleMidi (juce::MidiBuffer&);
    void setParamFromMidi (int index, float normalised);
    void timerCallback() override;
    static juce::File globalSettingsFile();
    void loadGlobalSettings();

    std::array<juce::RangedAudioParameter*, MidiControl::maxParams> learnParams {};
    std::array<bool, MidiControl::maxParams> movedByMidi {};
public:
    std::atomic<bool> resetMidiFeedback { false };   // set by the message thread, consumed by the audio thread
private:
    std::atomic<int> pendingProgram { -1 };
    int lastProgramSent = -1;
    juce::MidiBuffer midiOut;
    std::array<cestitka::GranularEngine::GrainView, GrainDisplay::maxGrains> grainScratch {};
    int displayDecimator = 0;
    double currentSampleRate = 44100.0;

    cestitka::GranularEngine engine;
    cestitka::WetFilters wetFilters;
    juce::SmoothedValue<float> monoMix;   // 0 = stereo, 1 = mono (cross-faded, no clicks)
    double lastBpm = 120.0;
    juce::AudioBuffer<float> wetBuffer, inBuffer, dryBuffer, srcBuffer;
    juce::SmoothedValue<float> dryGain, wetGain, bypassMix;

    struct Raw
    {
        std::atomic<float>* delay {}; std::atomic<float>* division {}; std::atomic<float>* sync {};
        std::atomic<float>* grain {}; std::atomic<float>* density {}; std::atomic<float>* pitch {};
        std::atomic<float>* mod {}; std::atomic<float>* feedback {}; std::atomic<float>* tone {};
        std::atomic<float>* blend {}; std::atomic<float>* spread {}; std::atomic<float>* mode {};
        std::atomic<float>* quant {}; std::atomic<float>* fbType {}; std::atomic<float>* freeze {};
        std::atomic<float>* bypass {}; std::atomic<float>* stereo {};
        std::atomic<float>* loCut {}; std::atomic<float>* hiCut {};
    } raw;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CestitkaProcessor)
};
