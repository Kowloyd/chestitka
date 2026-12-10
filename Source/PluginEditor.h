#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "PedalLookAndFeel.h"

//==============================================================================
/** Rotary pot with its silkscreened name and a live value read-out. */
class PedalKnob : public juce::Component
{
public:
    PedalKnob (juce::AudioProcessorValueTreeState&, const juce::String& paramID,
               const juce::String& name, bool small, const juce::String& tooltip);

    void resized() override;
    void paint (juce::Graphics&) override;

    juce::Slider slider;

private:
    juce::String name;
    bool small;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

//==============================================================================
class Footswitch : public juce::Button
{
public:
    Footswitch() : Button ({}) { setClickingTogglesState (true); }
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;
};

class MiniToggle : public juce::Button
{
public:
    MiniToggle() : Button ({}) { setClickingTogglesState (true); }
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;
};

class Led : public juce::Component
{
public:
    explicit Led (juce::Colour c) : colour (c) { setInterceptsMouseClicks (false, false); }
    void setLevel (float v) { if (std::abs (v - level) > 0.004f) { level = v; repaint(); } }
    float getLevel() const { return level; }
    void paint (juce::Graphics&) override;

private:
    juce::Colour colour;
    float level = 0.0f;
};

//==============================================================================
/** Everything on the pedal, laid out at a fixed base size and scaled as a whole. */
class PedalFace : public juce::Component
{
public:
    static constexpr int baseW = 460, baseH = 790;

    PedalFace (CestitkaProcessor&, PedalLookAndFeel&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void tick(); // called by the editor's timer

private:
    void drawEnclosure (juce::Graphics&, juce::Rectangle<float>);
    static void drawScrew (juce::Graphics&, juce::Point<float>, float r, float angle);
    static void drawJack (juce::Graphics&, juce::Rectangle<float>);

    CestitkaProcessor& proc;
    PedalLookAndFeel& lnf;
    juce::Image texture, logo;
    void drawTitle (juce::Graphics&, juce::Rectangle<float> enclosure);   // CHESTITKA! on top
    void drawBrand (juce::Graphics&);                                    // logo + fiftyONE³ at the bottom

    PedalKnob delay, division, grain, density, pitch, mod, feedback, tone, blend, mode, quant, fbType, spread;
    Footswitch freezeSwitch, bypassSwitch;
    MiniToggle syncToggle;
    Led freezeLed { Palette::ledFreeze }, onLed { Palette::ledOn }, grainLed { Palette::ledGrain };

    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;
    std::unique_ptr<BA> freezeAtt, bypassAtt, syncAtt;

    uint32_t lastTicks = 0;
};

//==============================================================================
class CestitkaEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit CestitkaEditor (CestitkaProcessor&);
    ~CestitkaEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override { face.tick(); }

    PedalLookAndFeel lnf;
    PedalFace face;
    juce::TooltipWindow tooltips { this, 900 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CestitkaEditor)
};
