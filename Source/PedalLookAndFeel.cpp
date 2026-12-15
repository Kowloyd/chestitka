#include "PedalLookAndFeel.h"
#include "BinaryData.h"

using namespace juce;

PedalLookAndFeel::PedalLookAndFeel()
{
    medium   = Typeface::createSystemTypefaceFor (BinaryData::InterMedium_otf,       BinaryData::InterMedium_otfSize);
    semibold = Typeface::createSystemTypefaceFor (BinaryData::InterSemiBold_otf,     BinaryData::InterSemiBold_otfSize);
    mBold    = Typeface::createSystemTypefaceFor (BinaryData::MontserratExtraBold_ttf, BinaryData::MontserratExtraBold_ttfSize);
    mRegular = Typeface::createSystemTypefaceFor (BinaryData::MontserratRegular_ttf,   BinaryData::MontserratRegular_ttfSize);
    mSemi    = Typeface::createSystemTypefaceFor (BinaryData::MontserratSemiBold_ttf,  BinaryData::MontserratSemiBold_ttfSize);

    setDefaultSansSerifTypeface (medium);
    setColour (Slider::textBoxTextColourId, Palette::silkscreen);

    // dark menus and dialogs
    setColour (PopupMenu::backgroundColourId,            Colour (0xff1d1e20));
    setColour (PopupMenu::textColourId,                  Palette::silkscreen);
    setColour (PopupMenu::headerTextColourId,            Palette::accent);
    setColour (PopupMenu::highlightedBackgroundColourId, Palette::accent.withAlpha (0.85f));
    setColour (PopupMenu::highlightedTextColourId,       Colour (0xff141414));
    setColour (AlertWindow::backgroundColourId,          Colour (0xff232427));
    setColour (AlertWindow::textColourId,                Palette::silkscreen);
    setColour (AlertWindow::outlineColourId,             Colour (0xff3c3f44));
    setColour (TextEditor::backgroundColourId,           Colour (0xff18191b));
    setColour (TextEditor::textColourId,                 Colours::white);
    setColour (TextEditor::outlineColourId,              Colour (0xff3c3f44));
    setColour (TextEditor::focusedOutlineColourId,       Palette::accent);
    setColour (TextEditor::highlightColourId,            Palette::accent.withAlpha (0.4f));
    setColour (TextButton::buttonColourId,               Colour (0xff2c2e32));
    setColour (TextButton::textColourOffId,              Palette::silkscreen);
    setColour (CaretComponent::caretColourId,            Palette::accent);
}

Font PedalLookAndFeel::getPopupMenuFont() { return valueFont (14.0f); }

Font PedalLookAndFeel::labelFont (float h) const { return Font (FontOptions (semibold).withHeight (h)).withExtraKerningFactor (0.14f); }
Font PedalLookAndFeel::brandBold (float h) const    { return Font (FontOptions (mBold).withHeight (h)); }
Font PedalLookAndFeel::brandRegular (float h) const { return Font (FontOptions (mRegular).withHeight (h)); }
Font PedalLookAndFeel::brandSemi (float h) const    { return Font (FontOptions (mSemi).withHeight (h)); }
Font PedalLookAndFeel::valueFont (float h) const { return Font (FontOptions (medium).withHeight (h)).withExtraKerningFactor (0.04f); }

//==============================================================================
void PedalLookAndFeel::drawTicks (Graphics& g, Point<float> c, float r, int numTicks, float a0, float a1)
{
    g.setColour (Palette::silkDim);
    for (int i = 0; i < numTicks; ++i)
    {
        const float t = numTicks > 1 ? (float) i / (float) (numTicks - 1) : 0.0f;
        const float a = a0 + t * (a1 - a0);
        const bool major = (i == 0 || i == numTicks - 1 || (numTicks > 7 && i == numTicks / 2));
        const float r0 = r * 1.14f, r1 = r * (major ? 1.30f : 1.24f);
        const auto p0 = c.getPointOnCircumference (r0, a);
        const auto p1 = c.getPointOnCircumference (r1, a);
        g.drawLine ({ p0, p1 }, major ? r * 0.06f : r * 0.045f);
    }
}

void PedalLookAndFeel::drawKnob (Graphics& g, Point<float> c, float r, float angle)
{
    // soft contact shadow on the enclosure
    {
        Path shadow;
        shadow.addEllipse (c.x - r * 1.04f, c.y - r * 0.96f, r * 2.08f, r * 2.2f);
        DropShadow (Colour (0xaa000000), (int) (r * 0.45f), { 0, (int) (r * 0.22f) }).drawForPath (g, shadow);
    }

    // skirt
    const Rectangle<float> skirt (c.x - r, c.y - r, r * 2, r * 2);
    g.setGradientFill (ColourGradient (Colour (0xff2b2d30), c.x, c.y - r, Colour (0xff0c0d0e), c.x, c.y + r, false));
    g.fillEllipse (skirt);

    // knurling
    g.setColour (Colour (0x26ffffff));
    for (int i = 0; i < 48; ++i)
    {
        const float a = MathConstants<float>::twoPi * (float) i / 48.0f + angle;
        g.drawLine ({ c.getPointOnCircumference (r * 0.84f, a), c.getPointOnCircumference (r * 0.985f, a) }, r * 0.035f);
    }
    g.setColour (Colour (0x66000000));
    g.drawEllipse (skirt.reduced (0.5f), 1.0f);

    // cap
    const float rc = r * 0.78f;
    const Rectangle<float> cap (c.x - rc, c.y - rc, rc * 2, rc * 2);
    ColourGradient capGrad (Colour (0xff45484d), c.x - rc * 0.5f, c.y - rc * 0.7f,
                            Colour (0xff17181a), c.x + rc * 0.6f, c.y + rc * 0.9f, true);
    g.setGradientFill (capGrad);
    g.fillEllipse (cap);

    // subtle machined rings on the cap
    g.setColour (Colour (0x10ffffff));
    for (float k = 0.25f; k < 0.95f; k += 0.18f)
        g.drawEllipse (cap.reduced (rc * k), 0.7f);

    // top highlight
    g.setGradientFill (ColourGradient (Colour (0x30ffffff), c.x, c.y - rc, Colour (0x00ffffff), c.x, c.y, false));
    g.fillEllipse (cap.reduced (rc * 0.04f));

    // pointer
    Path ptr;
    const float w = jmax (1.6f, r * 0.085f);
    ptr.addRoundedRectangle (-w * 0.5f, -rc * 0.94f, w, rc * 0.62f, w * 0.5f);
    g.setColour (Palette::silkscreen);
    g.fillPath (ptr, AffineTransform::rotation (angle).translated (c));
}

void PedalLookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos,
                                         float a0, float a1, Slider& s)
{
    const auto bounds = Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
    const float r = jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f / 1.36f;
    const auto c = bounds.getCentre();

    const int steps = (int) s.getProperties().getWithDefault ("steps", 11);
    drawTicks (g, c, r, steps, a0, a1);
    drawKnob (g, c, r, a0 + pos * (a1 - a0));

    if (s.isMouseButtonDown())   // highlight only while turning (no hover effects)
    {
        g.setColour (Palette::accent.withAlpha (0.5f));
        g.drawEllipse (c.x - r * 1.06f, c.y - r * 1.06f, r * 2.12f, r * 2.12f, 1.2f);
    }
}
