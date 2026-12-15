#pragma once

#include <JuceHeader.h>

namespace Palette
{
    const juce::Colour window      { 0xff111213 };
    const juce::Colour bodyTop     { 0xff3a3d41 };   // anthracite
    const juce::Colour bodyBottom  { 0xff26282b };
    const juce::Colour silkscreen  { 0xffe9e4d8 };   // warm off-white print
    const juce::Colour silkDim     { 0x99e9e4d8 };
    const juce::Colour accent      { 0xffcc6a44 };   // terracotta
    const juce::Colour beige       { 0xffd8c9ae };
    const juce::Colour softWhite   { 0xffefebe4 };
    const juce::Colour ledFreeze   { 0xff7fd4ff };
    const juce::Colour ledOn       { 0xffff4d2e };
    const juce::Colour ledGrain    { 0xffffb347 };
}

//==============================================================================
class PedalLookAndFeel : public juce::LookAndFeel_V4
{
public:
    PedalLookAndFeel();

    juce::Font labelFont (float height) const;
    juce::Font valueFont (float height) const;
    juce::Font brandBold (float height) const;     // Montserrat ExtraBold
    juce::Font brandRegular (float height) const;  // Montserrat Regular
    juce::Font brandSemi (float height) const;     // Montserrat SemiBold

    juce::Font getPopupMenuFont() override;

    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;

    static void drawKnob (juce::Graphics&, juce::Point<float> centre, float radius, float angle);
    static void drawTicks (juce::Graphics&, juce::Point<float> centre, float radius, int numTicks,
                           float startAngle, float endAngle);

    static constexpr float startAngle = juce::MathConstants<float>::pi * 1.2f;
    static constexpr float endAngle   = juce::MathConstants<float>::pi * 2.8f;

private:
    juce::Typeface::Ptr medium, semibold, mBold, mRegular, mSemi;
};
