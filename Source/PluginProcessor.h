#pragma once

#include <JuceHeader.h>
#include "GranularEngine.h"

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
class CestitkaProcessor : public juce::AudioProcessor
{
public:
    CestitkaProcessor();
    ~CestitkaProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 12.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorParameter* getBypassParameter() const override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    juce::AudioProcessorValueTreeState apvts;

    // for the GUI
    std::atomic<uint32_t> grainTicks { 0 };
    std::atomic<double>   hostBpm { 120.0 };

private:
    double currentDelaySamples (double sampleRate);

    cestitka::GranularEngine engine;
    juce::AudioBuffer<float> wetBuffer, inBuffer;
    juce::SmoothedValue<float> dryGain, wetGain, bypassMix;
    int currentProgram = 0;

    struct Raw
    {
        std::atomic<float>* delay {}; std::atomic<float>* division {}; std::atomic<float>* sync {};
        std::atomic<float>* grain {}; std::atomic<float>* density {}; std::atomic<float>* pitch {};
        std::atomic<float>* mod {}; std::atomic<float>* feedback {}; std::atomic<float>* tone {};
        std::atomic<float>* blend {}; std::atomic<float>* spread {}; std::atomic<float>* mode {};
        std::atomic<float>* quant {}; std::atomic<float>* fbType {}; std::atomic<float>* freeze {};
        std::atomic<float>* bypass {};
    } raw;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CestitkaProcessor)
};
