#include "PluginEditor.h"
#include "BinaryData.h"

using namespace juce;

//==============================================================================
// PedalKnob
//==============================================================================
PedalKnob::PedalKnob (AudioProcessorValueTreeState& state, const String& paramID,
                      const String& n, bool isSmall, const String& tip)
    : name (n), small (isSmall)
{
    slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (PedalLookAndFeel::startAngle, PedalLookAndFeel::endAngle, true);
    slider.setMouseDragSensitivity (small ? 160 : 260);
    slider.setVelocityBasedMode (false);
    slider.setTooltip (tip);
    addAndMakeVisible (slider);

    auto* param = state.getParameter (paramID);
    jassert (param != nullptr);

    if (auto* choice = dynamic_cast<AudioParameterChoice*> (param))
        slider.getProperties().set ("steps", choice->choices.size());
    else
        slider.getProperties().set ("steps", 11);

    attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (state, paramID, slider);
    slider.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
    slider.onValueChange = [this] { repaint(); };
}

void PedalKnob::resized()
{
    auto b = getLocalBounds();
    const int knobSize = small ? 64 : 86;
    slider.setBounds (b.removeFromTop (knobSize).withSizeKeepingCentre (knobSize, knobSize));
}

void PedalKnob::paint (Graphics& g)
{
    auto& lf = dynamic_cast<PedalLookAndFeel&> (getLookAndFeel());
    auto b = getLocalBounds().toFloat();
    b.removeFromTop ((float) slider.getBottom() - (small ? 4.0f : 6.0f));

    g.setColour (Palette::silkscreen);
    g.setFont (lf.labelFont (small ? 10.0f : 12.0f));
    g.drawText (name, b.removeFromTop (small ? 14.0f : 17.0f), Justification::centred, false);

    g.setColour (slider.isMouseOverOrDragging() ? Palette::accent : Palette::silkDim);
    g.setFont (lf.valueFont (small ? 10.0f : 11.0f));
    g.drawText (slider.getTextFromValue (slider.getValue()), b.removeFromTop (14.0f), Justification::centred, false);
}

//==============================================================================
// Footswitch / toggle / LED
//==============================================================================
void Footswitch::paintButton (Graphics& g, bool highlighted, bool down)
{
    const auto b = getLocalBounds().toFloat();
    const auto c = b.getCentre();
    const float r = jmin (b.getWidth(), b.getHeight()) * 0.5f - 4.0f;

    // hex nut
    Path hex;
    hex.addPolygon (c, 6, r, MathConstants<float>::pi / 6.0f);
    DropShadow (Colour (0x99000000), 10, { 0, 4 }).drawForPath (g, hex);
    g.setGradientFill (ColourGradient (Colour (0xffb9bdc2), c.x, c.y - r, Colour (0xff55595e), c.x, c.y + r, false));
    g.fillPath (hex);
    g.setColour (Colour (0x55000000));
    g.strokePath (hex, PathStrokeType (1.0f));

    // threaded collar
    const float rc = r * 0.74f;
    g.setGradientFill (ColourGradient (Colour (0xff6b6f74), c.x, c.y - rc, Colour (0xff2c2e31), c.x, c.y + rc, false));
    g.fillEllipse (c.x - rc, c.y - rc, rc * 2, rc * 2);

    // dome (pressed = slightly smaller and darker)
    const float rd = rc * (down ? 0.80f : 0.84f);
    ColourGradient dome (Colour (0xfff2f3f5), c.x - rd * 0.35f, c.y - rd * 0.45f,
                         Colour (0xff6f7379), c.x + rd * 0.6f, c.y + rd * 0.9f, true);
    if (down) dome.multiplyOpacity (0.85f);
    g.setGradientFill (dome);
    g.fillEllipse (c.x - rd, c.y - rd, rd * 2, rd * 2);
    g.setColour (Colour (0x40000000));
    g.drawEllipse (c.x - rd, c.y - rd, rd * 2, rd * 2, 1.0f);

    if (highlighted)
    {
        g.setColour (Palette::accent.withAlpha (0.35f));
        g.drawEllipse (c.x - rc - 1, c.y - rc - 1, rc * 2 + 2, rc * 2 + 2, 1.2f);
    }
}

void MiniToggle::paintButton (Graphics& g, bool highlighted, bool)
{
    const auto b = getLocalBounds().toFloat();
    const auto c = b.getCentre();
    const float r = jmin (b.getWidth(), b.getHeight()) * 0.5f;

    // nut
    g.setGradientFill (ColourGradient (Colour (0xffa9adb2), c.x, c.y - r * 0.5f, Colour (0xff4a4d51), c.x, c.y + r * 0.5f, false));
    g.fillEllipse (c.x - r * 0.42f, c.y - r * 0.42f, r * 0.84f, r * 0.84f);

    // bat lever points at the active label: up = FREE, down = SYNC
    const float dir = getToggleState() ? 1.0f : -1.0f;
    const Point<float> tip (c.x, c.y + dir * r * 0.92f);
    g.setColour (Colour (0x66000000));
    g.drawLine ({ c.translated (1.5f, 1.5f), tip.translated (1.5f, 1.5f) }, r * 0.22f);
    g.setGradientFill (ColourGradient (Colour (0xffe6e8eb), c.x - r * 0.1f, c.y, Colour (0xff8a8e93), c.x + r * 0.1f, c.y, false));
    g.drawLine ({ c, tip }, r * 0.2f);
    g.fillEllipse (tip.x - r * 0.16f, tip.y - r * 0.16f, r * 0.32f, r * 0.32f);

    if (highlighted)
    {
        g.setColour (Palette::accent.withAlpha (0.35f));
        g.drawEllipse (b.reduced (1.0f), 1.0f);
    }
}

void Led::paint (Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    const auto c = b.getCentre();
    const float r = jmin (b.getWidth(), b.getHeight()) * 0.5f;
    const float rl = r * 0.34f;

    if (level > 0.01f)
    {
        ColourGradient glow (colour.withAlpha (0.55f * level), c.x, c.y, colour.withAlpha (0.0f), c.x + r, c.y, true);
        g.setGradientFill (glow);
        g.fillEllipse (b);
    }

    // bezel
    g.setColour (Colour (0xff141516));
    g.fillEllipse (c.x - rl * 1.45f, c.y - rl * 1.45f, rl * 2.9f, rl * 2.9f);

    // lens
    const auto off = colour.darker (2.6f).withMultipliedSaturation (0.5f);
    const auto lit = off.interpolatedWith (colour.brighter (0.25f), level);
    ColourGradient lens (lit.brighter (0.6f * level + 0.15f), c.x - rl * 0.3f, c.y - rl * 0.4f, lit, c.x + rl, c.y + rl, true);
    g.setGradientFill (lens);
    g.fillEllipse (c.x - rl, c.y - rl, rl * 2, rl * 2);
    g.setColour (Colour (0x55ffffff));
    g.fillEllipse (c.x - rl * 0.45f, c.y - rl * 0.6f, rl * 0.5f, rl * 0.38f);
}

//==============================================================================
// PedalFace
//==============================================================================
namespace
{
    const Rectangle<float> enclosureBounds { 22.0f, 40.0f, 416.0f, 732.0f };

}

PedalFace::PedalFace (CestitkaProcessor& p, PedalLookAndFeel& l)
    : proc (p), lnf (l),
      delay    (p.apvts, ParamID::delay,    "DELAY",    false, "Delay time - where the grains are taken from (0 - 2.5 s)"),
      division (p.apvts, ParamID::division, "DELAY",    false, "Delay time as a note division of the host tempo"),
      grain    (p.apvts, ParamID::grain,    "GRAIN",    false, "Grain size (5 - 500 ms)"),
      density  (p.apvts, ParamID::density,  "DENSITY",  false, "How many grains are started per second"),
      pitch    (p.apvts, ParamID::pitch,    "PITCH",    false, "Grain pitch (+/- 12 semitones). In RANDOM PITCH and PITCH LFO modes this is the range"),
      mod      (p.apvts, ParamID::mod,      "MOD",      false, "Mode-dependent: randomness, LFO rate, detune amount or texture"),
      feedback (p.apvts, ParamID::feedback, "FEEDBACK", false, "Amount of repeats. Full clockwise = endless, held by a soft limiter"),
      tone     (p.apvts, ParamID::tone,     "TONE",     false, "Low-pass filter in the feedback path - darker repeats to the left"),
      blend    (p.apvts, ParamID::blend,    "BLEND",    false, "Dry / wet (equal-power: even loudness across the knob)"),
      mode     (p.apvts, ParamID::mode,     "MODE",     true,  "Random · Density · LFO · Random Pitch · Reverse · Detune · Pitch Density · Pitch LFO"),
      quant    (p.apvts, ParamID::quant,    "QUANTIZE", true,  "Pitch quantization"),
      fbType   (p.apvts, ParamID::fbType,   "FB TYPE",  true,  "Reprocess: repeats are granulated again · Post: clean echo of the grains · Ping-Pong · Grain Repeat: stuttering grains"),
      spread   (p.apvts, ParamID::spread,   "SPREAD",   true,  "Random stereo placement of the grains")
{
    for (auto* k : { &delay, &division, &grain, &density, &pitch, &mod, &feedback, &tone, &blend,
                     &mode, &quant, &fbType, &spread })
        addAndMakeVisible (k);

    freezeSwitch.setTooltip ("FREEZE - hold the sound that is in the buffer");
    bypassSwitch.setTooltip ("ON / OFF (trails ring out when switched off)");
    syncToggle.setTooltip ("SYNC - delay time follows the host tempo");

    addAndMakeVisible (freezeSwitch);
    addAndMakeVisible (bypassSwitch);
    addAndMakeVisible (syncToggle);
    addAndMakeVisible (freezeLed);
    addAndMakeVisible (onLed);
    addAndMakeVisible (grainLed);

    freezeAtt = std::make_unique<BA> (p.apvts, ParamID::freeze, freezeSwitch);
    bypassAtt = std::make_unique<BA> (p.apvts, ParamID::bypass, bypassSwitch);
    syncAtt   = std::make_unique<BA> (p.apvts, ParamID::sync,   syncToggle);

   #if __has_include("BinaryData.h")
    // optional logo: compiled in when Resources/logo.png is listed in CMakeLists.txt
    for (int i = 0; i < BinaryData::namedResourceListSize; ++i)
        if (String (BinaryData::originalFilenames[i]) == "logo.png")
        {
            int size = 0;
            if (auto* data = BinaryData::getNamedResource (BinaryData::namedResourceList[i], size))
                logo = ImageCache::getFromMemory (data, size);
        }
   #endif

    // powder-coat texture, made once
    texture = Image (Image::ARGB, baseW, baseH, true);
    {
        Random rnd (0xC357);
        Image::BitmapData bd (texture, Image::BitmapData::writeOnly);
        for (int y = 0; y < baseH; ++y)
            for (int x = 0; x < baseW; ++x)
            {
                const auto v = (uint8) rnd.nextInt (256);
                bd.setPixelColour (x, y, Colour (v, v, v, (uint8) 14));
            }
    }

    setSize (baseW, baseH);
    tick();
}

void PedalFace::resized()
{
    const auto e = enclosureBounds;
    const float colW = e.getWidth() / 4.0f;
    auto colX = [&] (int i) { return (int) (e.getX() + colW * (i + 0.5f)); };

    const int bigW = 98, bigH = 122;
    auto placeBig = [&] (PedalKnob& k, int col, int cy) { k.setBounds (colX (col) - bigW / 2, cy - 43, bigW, bigH); };

    placeBig (delay,    0, 214);  placeBig (division, 0, 214);
    placeBig (grain,    1, 214);
    placeBig (density,  2, 214);
    placeBig (pitch,    3, 214);

    placeBig (mod,      0, 352);
    placeBig (feedback, 1, 352);
    placeBig (tone,     2, 352);
    placeBig (blend,    3, 352);

    const int smW = 100, smH = 96;
    auto placeSmall = [&] (PedalKnob& k, int col, int cy) { k.setBounds (colX (col) - smW / 2, cy - 32, smW, smH); };
    placeSmall (mode,   0, 486);
    placeSmall (quant,  1, 486);
    placeSmall (fbType, 2, 486);
    placeSmall (spread, 3, 486);

    const int fsY = 690, fsSize = 84;
    const int leftX = colX (0) + 18, rightX = colX (3) - 18;
    freezeSwitch.setBounds (leftX - fsSize / 2, fsY - fsSize / 2, fsSize, fsSize);
    bypassSwitch.setBounds (rightX - fsSize / 2, fsY - fsSize / 2, fsSize, fsSize);

    freezeLed.setBounds (leftX - 16, 584, 32, 32);
    onLed.setBounds     (rightX - 16, 584, 32, 32);

    const int cx = (int) e.getCentreX();
    // LED row: GRAIN lamp and the SYNC toggle sit between the footswitch LEDs
    grainLed.setBounds   (cx - 52, 588, 24, 24);
    syncToggle.setBounds (cx + 25, 585, 30, 30);
}

void PedalFace::tick()
{
    auto& s = proc.apvts;
    const bool sync = s.getRawParameterValue (ParamID::sync)->load() > 0.5f;
    if (delay.isVisible() == sync || division.isVisible() != sync)
    {
        delay.setVisible (! sync);
        division.setVisible (sync);
    }

    freezeLed.setLevel (s.getRawParameterValue (ParamID::freeze)->load() > 0.5f ? 1.0f : 0.0f);
    const bool on = s.getRawParameterValue (ParamID::bypass)->load() < 0.5f;
    onLed.setLevel (on ? 1.0f : 0.0f);

    // grain LED: flashes on new grains, decays between them
    const auto ticks = proc.grainTicks.load (std::memory_order_relaxed);
    float lvl = grainLed.getLevel() * 0.72f;
    if (ticks != lastTicks && on) lvl = jmax (lvl, 0.9f);
    lastTicks = ticks;
    grainLed.setLevel (lvl);
}

//------------------------------------------------------------------------------
void PedalFace::drawScrew (Graphics& g, Point<float> c, float r, float angle)
{
    g.setColour (Colour (0x66000000));
    g.fillEllipse (c.x - r - 0.5f, c.y - r + 1.0f, r * 2 + 1, r * 2 + 1);
    g.setGradientFill (ColourGradient (Colour (0xffc4c7cb), c.x - r * 0.4f, c.y - r * 0.6f, Colour (0xff4e5156), c.x + r, c.y + r, true));
    g.fillEllipse (c.x - r, c.y - r, r * 2, r * 2);
    g.setColour (Colour (0xaa1a1b1d));
    const auto d = Point<float> (std::cos (angle), std::sin (angle)) * (r * 0.72f);
    g.drawLine ({ c - d, c + d }, r * 0.28f);
    const auto d2 = Point<float> (-d.y, d.x);
    g.drawLine ({ c - d2, c + d2 }, r * 0.28f);
}

void PedalFace::drawJack (Graphics& g, Rectangle<float> r)
{
    g.setGradientFill (ColourGradient (Colour (0xff9da1a6), r.getX(), r.getY(), Colour (0xff3f4246), r.getRight(), r.getY(), false));
    g.fillRoundedRectangle (r, 3.0f);
    const auto hole = r.withSizeKeepingCentre (r.getWidth() * 0.46f, r.getHeight() * 0.42f).withY (r.getY() + 3.0f);
    g.setColour (Colour (0xff0b0b0c));
    g.fillRoundedRectangle (hole, 2.0f);
}

void PedalFace::drawEnclosure (Graphics& g, Rectangle<float> e)
{
    const float corner = 26.0f;
    Path body;
    body.addRoundedRectangle (e, corner);

    // jacks on the top edge, behind the body
    drawJack (g, { e.getX() + 70.0f,  e.getY() - 20.0f, 52.0f, 30.0f });
    drawJack (g, { e.getRight() - 122.0f, e.getY() - 20.0f, 52.0f, 30.0f });
    drawJack (g, { e.getCentreX() - 22.0f, e.getY() - 16.0f, 44.0f, 24.0f });

    DropShadow (Colour (0xcc000000), 34, { 0, 14 }).drawForPath (g, body);

    g.setGradientFill (ColourGradient (Palette::bodyTop, e.getX(), e.getY(), Palette::bodyBottom, e.getX(), e.getBottom(), false));
    g.fillPath (body);

    {
        Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (body);
        g.drawImageAt (texture, 0, 0);

        // soft sheen across the face
        g.setGradientFill (ColourGradient (Colour (0x16ffffff), e.getX(), e.getY(), Colour (0x00ffffff), e.getCentreX(), e.getCentreY(), false));
        g.fillPath (body);
    }

    // edge bevel
    g.setGradientFill (ColourGradient (Colour (0x40ffffff), e.getX(), e.getY(), Colour (0x18000000), e.getX(), e.getBottom(), false));
    g.strokePath (body, PathStrokeType (1.6f));
    g.setColour (Colour (0x80000000));
    g.drawRoundedRectangle (e.expanded (0.8f), corner + 0.8f, 1.0f);

    // screws
    const float inset = 17.0f;
    drawScrew (g, { e.getX() + inset, e.getY() + inset }, 6.0f, 0.3f);
    drawScrew (g, { e.getRight() - inset, e.getY() + inset }, 6.0f, 1.1f);
    drawScrew (g, { e.getX() + inset, e.getBottom() - inset }, 6.0f, 0.7f);
    drawScrew (g, { e.getRight() - inset, e.getBottom() - inset }, 6.0f, 1.4f);

    // ---- silkscreen
    g.setColour (Palette::silkDim);
    g.setFont (lnf.labelFont (8.5f));
    g.drawText ("OUT", Rectangle<float> (e.getX() + 70.0f, e.getY() + 10.0f, 52.0f, 12.0f), Justification::centred);
    g.drawText ("DC 9V", Rectangle<float> (e.getCentreX() - 30.0f, e.getY() + 10.0f, 60.0f, 12.0f), Justification::centred);
    g.drawText ("IN", Rectangle<float> (e.getRight() - 122.0f, e.getY() + 10.0f, 52.0f, 12.0f), Justification::centred);

    drawTitle (g, e);
    drawBrand (g);

    // section line above the small controls
    g.setColour (Colour (0x22ffffff));
    g.fillRect (Rectangle<float> (e.getX() + 34.0f, 430.0f, e.getWidth() - 68.0f, 1.0f));
    g.setColour (Colour (0x30000000));
    g.fillRect (Rectangle<float> (e.getX() + 34.0f, 431.0f, e.getWidth() - 68.0f, 1.0f));

    // footswitch area labels
    g.setColour (Palette::silkscreen);
    g.setFont (lnf.labelFont (10.0f));
    const auto fl = freezeSwitch.getBounds().toFloat();
    const auto bl = bypassSwitch.getBounds().toFloat();
    g.drawText ("FREEZE", Rectangle<float> (fl.getX(), fl.getBottom() - 2.0f, fl.getWidth(), 14.0f), Justification::centred);
    g.drawText ("ON", Rectangle<float> (bl.getX(), bl.getBottom() - 2.0f, bl.getWidth(), 14.0f), Justification::centred);

    g.setFont (lnf.labelFont (8.5f));
    g.setColour (Palette::silkDim);
    const auto gl = grainLed.getBounds().toFloat();
    g.drawText ("GRAIN", Rectangle<float> (gl.getCentreX() - 30.0f, gl.getY() - 13.0f, 60.0f, 12.0f), Justification::centred);
    const auto sl = syncToggle.getBounds().toFloat();
    g.drawText ("SYNC", Rectangle<float> (sl.getCentreX() - 30.0f, sl.getBottom() + 2.0f, 60.0f, 12.0f), Justification::centred);
    g.drawText ("FREE", Rectangle<float> (sl.getCentreX() - 30.0f, sl.getY() - 13.0f, 60.0f, 12.0f), Justification::centred);
}

void PedalFace::drawTitle (Graphics& g, Rectangle<float> e)
{
    const float cx = e.getCentreX();
    float y = e.getY() + 36.0f;

    g.setColour (Palette::silkscreen);
    g.setFont (lnf.brandBold (33.0f));
    g.drawFittedText ("CHESTITKA!", Rectangle<float> (e.getX() + 30.0f, y, e.getWidth() - 60.0f, 40.0f).toNearestInt(),
                      Justification::centred, 1, 0.9f);
    y += 46.0f;

    g.setFont (lnf.labelFont (10.5f));
    g.setColour (Colours::white);
    g.drawText (String (CharPointer_UTF8 ("GRANULAR DELAY  \xc2\xb7  PITCH")),
                Rectangle<float> (e.getX(), y - 1.0f, e.getWidth(), 16.0f), Justification::centred);

    g.setColour (Palette::accent.withAlpha (0.8f));
    g.fillRect (Rectangle<float> (cx - 18.0f, y + 23.0f, 36.0f, 1.4f));
}

void PedalFace::drawBrand (Graphics& g)
{
    // centred between the two footswitches, bottom aligned with their labels
    const float cx = (float) freezeSwitch.getBounds().getRight()
                   + (float) (bypassSwitch.getX() - freezeSwitch.getRight()) * 0.5f;
    const float labelBaseline = (float) freezeSwitch.getBottom() + 9.0f;
    const float logoH = 68.0f;

    if (logo.isValid())
    {
        const float w = logoH * (float) logo.getWidth() / (float) logo.getHeight();
        Graphics::ScopedSaveState ss (g);
        g.setImageResamplingQuality (Graphics::highResamplingQuality);
        g.setOpacity (1.0f);   // drawImage uses the current colour's alpha
        g.drawImage (logo, Rectangle<float> (cx - w * 0.5f, labelBaseline - 17.0f - logoH, w, logoH),
                     RectanglePlacement::centred);
    }

    // fiftyONE³  ("fifty" regular, "ONE" bold, cube = raised 3)
    const auto fRegular = lnf.brandRegular (13.0f);
    const auto fBold    = lnf.brandBold (13.0f);
    const auto fCube    = lnf.brandBold (8.5f);
    const String a ("fifty"), b ("ONE"), c ("3");
    const float wa = GlyphArrangement::getStringWidth (fRegular, a);
    const float wb = GlyphArrangement::getStringWidth (fBold, b);
    const float wc = GlyphArrangement::getStringWidth (fCube, c);
    float x = cx - (wa + wb + 1.5f + wc) * 0.5f;

    g.setColour (Palette::silkscreen);
    g.setFont (fRegular); g.drawSingleLineText (a, roundToInt (x), roundToInt (labelBaseline)); x += wa;
    g.setFont (fBold);    g.drawSingleLineText (b, roundToInt (x), roundToInt (labelBaseline)); x += wb + 1.5f;
    g.setColour (Palette::accent);
    g.setFont (fCube);    g.drawSingleLineText (c, roundToInt (x), roundToInt (labelBaseline - 5.5f));
}

void PedalFace::paint (Graphics& g)
{
    drawEnclosure (g, enclosureBounds);
}

//==============================================================================
// Editor
//==============================================================================
CestitkaEditor::CestitkaEditor (CestitkaProcessor& p)
    : AudioProcessorEditor (p), face (p, lnf)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (face);

    setResizable (true, true);
    setResizeLimits (PedalFace::baseW * 6 / 10, PedalFace::baseH * 6 / 10,
                     PedalFace::baseW * 2,      PedalFace::baseH * 2);
    getConstrainer()->setFixedAspectRatio ((double) PedalFace::baseW / (double) PedalFace::baseH);
    setSize (PedalFace::baseW, PedalFace::baseH);

    startTimerHz (30);
}

CestitkaEditor::~CestitkaEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void CestitkaEditor::paint (Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    g.setGradientFill (ColourGradient (Colour (0xff1b1c1e), b.getCentreX(), b.getHeight() * 0.35f,
                                       Palette::window, b.getCentreX(), b.getBottom() * 1.1f, true));
    g.fillAll();
}

void CestitkaEditor::resized()
{
    const float scale = (float) getWidth() / (float) PedalFace::baseW;
    face.setTransform (AffineTransform::scale (scale));
    face.setBounds (0, 0, PedalFace::baseW, PedalFace::baseH);
}
