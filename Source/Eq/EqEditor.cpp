#include "EqEditor.h"

using namespace juce;
using namespace swell::analog;

namespace
{
constexpr int W = 1180, H = 470;
const Colour ink (0xfff0ead8);
const Colour panelPaint (0xff52667a);   // gris-bleu martelé des vieux égaliseurs à lampes

// Rangée du haut : section programme. Rangée du bas : médiums et étage de sortie.
constexpr int row1 = 166, row2 = 364;
constexpr int bigKnob = 106, midKnob = 100, smallKnob = 70, chicken = 82;

// Arc de chaque sélecteur cranté (demi-angle, radians) : peu de positions = arc court.
constexpr float arcLow = 1.15f, arcHigh = 2.1f, arcAtten = 0.9f, arcPeak = 1.5f, arcDip = 2.36f;

const Image& bluePaint()
{
    static const Image img = paintedPanel (W * 2, H * 2, panelPaint, 0.6f, 0x5e);
    return img;
}

void engravedLine (Graphics& g, Point<float> a, Point<float> b)
{
    const bool horizontal = std::abs (a.y - b.y) < 0.5f;
    g.setColour (Colours::black.withAlpha (0.45f));
    g.drawLine ({ a, b }, 1.2f);
    g.setColour (Colours::white.withAlpha (0.16f));
    const auto o = horizontal ? Point<float> (0, 1.2f) : Point<float> (1.2f, 0);
    g.drawLine ({ a + o, b + o }, 1.0f);
}

ScaleSpec scale (Point<int> c, float knobSize, float halfArc, StringArray labels, int minor = 1, float font = 10)
{
    ScaleSpec s;
    s.centre = c.toFloat();
    s.radius = knobSize * 0.5f * 0.88f;
    s.tickLen = knobSize > 90 ? 6.0f : 4.5f;
    s.labelRadius = s.radius + s.tickLen + font * 0.75f;
    s.start = -halfArc; s.end = halfArc;
    s.labels = labels; s.minorPerMajor = minor; s.fontSize = font; s.ink = ink;
    return s;
}

const StringArray zeroToTen { "0", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10" };
}

EqEditor::EqEditor (EqProcessor& p)
    : AnalogEditor (p, W, H), vblank (this, [this] { tick(); })
{
    panel.drawStatic = [this] (Graphics& g) { drawFacePlate (g); };

    selector (lowFreq, "lowFreq", { 140, row1 }, arcLow);
    attach (lowBoost, "lowBoost", bigKnob, { 264, row1 });
    attach (lowAtten, "lowAtten", bigKnob, { 400, row1 });
    attach (highBoost, "highBoost", bigKnob, { 548, row1 });
    attach (bandwidth, "bandwidth", smallKnob, { 666, row1 });
    selector (highFreq, "highFreq", { 778, row1 }, arcHigh);
    attach (highAtten, "highAtten", bigKnob, { 922, row1 });
    selector (attenSel, "attenSel", { 1046, row1 }, arcAtten);

    selector (lowMidFreq, "lowMidFreq", { 136, row2 }, arcPeak);
    attach (lowMid, "lowMid", midKnob, { 262, row2 });
    selector (dipFreq, "dipFreq", { 388, row2 }, arcDip);
    attach (dip, "dip", midKnob, { 512, row2 });
    selector (highMidFreq, "highMidFreq", { 634, row2 }, arcPeak);
    attach (highMid, "highMid", midKnob, { 756, row2 });
    attach (drive, "drive", smallKnob, { 864, row2 });
    attach (output, "output", smallKnob, { 962, row2 });
    attach (mix, "mix", 60, { 1052, row2 - 26 });

    panel.addAndMakeVisible (power);
    power.setBounds (Rectangle<int> (50, 50).withCentre ({ 1036, row2 + 38 }));
    powerAttach = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, "power", power);
    panel.addAndMakeVisible (lamp);
    lamp.setBounds (Rectangle<int> (30, 30).withCentre ({ 1084, row2 + 38 }));

    panel.addAndMakeVisible (presets);
    presets.setBounds (604, 17, 250, 28);
    panel.addAndMakeVisible (badge);
    badge.setBounds (390, 444, 400, 18);

    restoreSize();
}

void EqEditor::selector (Knob& k, const String& id, Point<int> centre, float halfArc)
{
    k.setRotaryParameters (MathConstants<float>::twoPi - halfArc, MathConstants<float>::twoPi + halfArc, true);
    k.setMouseDragSensitivity (120);
    attach (k, id, chicken, centre);
}

void EqEditor::tick()
{
    presets.refresh();
    lamp.setLit (power.getToggleState());
}

void EqEditor::drawFacePlate (Graphics& g)
{
    const auto full = Rectangle<float> (0, 0, (float) W, (float) H);
    g.drawImage (bluePaint(), full, RectanglePlacement::stretchToFit);
    drawPanelLight (g, full, 0.9f);
    drawBevelEdge (g, full, 0, 1.0f);
    drawRackEar (g, { 0, 0, 52, (float) H }, panelPaint, true);
    drawRackEar (g, { (float) W - 52, 0, 52, (float) H }, panelPaint, true);

    // En-tête sérigraphié.
    drawPrinted (g, "S W E L L", { 72, 16, 200, 30 }, panelFont (24, true), ink, Justification::centredLeft);
    g.setColour (ink.withAlpha (0.7f));
    g.fillRect (72.0f, 47.0f, 150.0f, 1.2f);
    drawPrinted (g, "TUBE EQ", { 232, 16, 140, 30 }, panelFont (24, false), ink, Justification::centredLeft);
    drawPrinted (g, "PROGRAM EQUALIZER", { 382, 22, 210, 20 }, panelFont (11.5f, true), ink.withAlpha (0.85f), Justification::centredLeft);
    drawPrinted (g, "PASSIVE  -  VACUUM TUBE", { 880, 22, 222, 20 }, panelFont (10, true), ink.withAlpha (0.6f), Justification::centredRight);

    // Séparations gravées entre les sections.
    engravedLine (g, { 72, 268 }, { 1108, 268 });
    engravedLine (g, { 470, 62 }, { 470, 254 });
    engravedLine (g, { 846, 62 }, { 846, 254 });
    engravedLine (g, { 810, 282 }, { 810, 436 });

    // Titres de sections avec accolades gravées.
    auto bracket = [&g] (float x0, float x1, float y, const String& text)
    {
        const auto font = panelFont (10.5f, true);
        const float tw = GlyphArrangement::getStringWidth (font, text) + 18;
        const float mid = (x0 + x1) * 0.5f;
        g.setColour (ink.withAlpha (0.55f));
        g.drawLine (x0, y, mid - tw * 0.5f, y, 1.0f);
        g.drawLine (mid + tw * 0.5f, y, x1, y, 1.0f);
        g.drawLine (x0, y, x0, y + 5, 1.0f);
        g.drawLine (x1, y, x1, y + 5, 1.0f);
        drawPrinted (g, text, { mid - tw * 0.5f, y - 8, tw, 16 }, font, ink);
    };
    bracket (96, 452, 70, "LOW FREQUENCY");
    bracket (490, 828, 70, "HIGH FREQUENCY");
    bracket (866, 1100, 70, "ATTENUATION");
    bracket (96, 790, 286, "MID FREQUENCY");
    bracket (830, 1100, 286, "OUTPUT STAGE");

    // --- Rangée du haut ---------------------------------------------------------------------------
    const float lab1 = (float) row1 + 72;
    drawKnobScale (g, scale ({ 140, row1 }, chicken, arcLow, { "20", "30", "60", "100" }, 1, 10));
    drawPrinted (g, "CPS", { 100, lab1, 80, 16 }, panelFont (11, true), ink);
    drawKnobScale (g, scale ({ 264, row1 }, bigKnob, 2.36f, zeroToTen, 2, 9.5f));
    drawPrinted (g, "BOOST", { 214, lab1, 100, 16 }, panelFont (12, true), ink);
    drawKnobScale (g, scale ({ 400, row1 }, bigKnob, 2.36f, zeroToTen, 2, 9.5f));
    drawPrinted (g, "ATTEN", { 350, lab1, 100, 16 }, panelFont (12, true), ink);

    drawKnobScale (g, scale ({ 548, row1 }, bigKnob, 2.36f, zeroToTen, 2, 9.5f));
    drawPrinted (g, "BOOST", { 498, lab1, 100, 16 }, panelFont (12, true), ink);
    drawKnobScale (g, scale ({ 666, row1 }, smallKnob, 2.36f, { "SHARP", "", "", "", "BROAD" }, 2, 8));
    drawPrinted (g, "BANDWIDTH", { 616, lab1, 100, 16 }, panelFont (10.5f, true), ink);
    drawKnobScale (g, scale ({ 778, row1 }, chicken, arcHigh, { "3", "4", "5", "8", "10", "12", "16" }, 1, 10));
    drawPrinted (g, "KCS", { 738, lab1, 80, 16 }, panelFont (11, true), ink);

    drawKnobScale (g, scale ({ 922, row1 }, bigKnob, 2.36f, zeroToTen, 2, 9.5f));
    drawPrinted (g, "ATTEN", { 872, lab1, 100, 16 }, panelFont (12, true), ink);
    drawKnobScale (g, scale ({ 1046, row1 }, chicken, arcAtten, { "5", "10", "20" }, 1, 10));
    drawPrinted (g, "ATTEN SEL", { 1001, lab1, 90, 16 }, panelFont (10.5f, true), ink);
    drawPrinted (g, "KCS", { 1006, lab1 + 15, 80, 12 }, panelFont (8, true), ink.withAlpha (0.65f));

    // --- Rangée du bas ----------------------------------------------------------------------------
    const float lab2 = (float) row2 + 66;
    drawKnobScale (g, scale ({ 136, row2 }, chicken, arcPeak, { "200", "300", "500", "700", "1K" }, 1, 9.5f));
    drawPrinted (g, "LOW PEAK", { 91, lab2, 90, 16 }, panelFont (10.5f, true), ink);
    drawKnobScale (g, scale ({ 262, row2 }, midKnob, 2.36f, zeroToTen, 2, 9));
    drawPrinted (g, "BOOST", { 212, lab2, 100, 16 }, panelFont (11.5f, true), ink);

    drawKnobScale (g, scale ({ 388, row2 }, chicken, arcDip, { "200", "300", "500", "700", "1K", "1.5", "2K", "3K", "4K", "5K", "7K" }, 1, 8.5f));
    drawPrinted (g, "DIP", { 343, lab2, 90, 16 }, panelFont (10.5f, true), ink);
    drawKnobScale (g, scale ({ 512, row2 }, midKnob, 2.36f, zeroToTen, 2, 9));
    drawPrinted (g, "ATTEN", { 462, lab2, 100, 16 }, panelFont (11.5f, true), ink);

    drawKnobScale (g, scale ({ 634, row2 }, chicken, arcPeak, { "1.5", "2K", "3K", "4K", "5K" }, 1, 9.5f));
    drawPrinted (g, "HIGH PEAK", { 589, lab2, 90, 16 }, panelFont (10.5f, true), ink);
    drawKnobScale (g, scale ({ 756, row2 }, midKnob, 2.36f, zeroToTen, 2, 9));
    drawPrinted (g, "BOOST", { 706, lab2, 100, 16 }, panelFont (11.5f, true), ink);

    drawKnobScale (g, scale ({ 864, row2 }, smallKnob, 2.36f, { "0", "", "", "", "", "5", "", "", "", "", "10" }, 1, 8.5f));
    drawPrinted (g, "TUBE DRIVE", { 814, lab2, 100, 16 }, panelFont (10.5f, true), ink);
    drawKnobScale (g, scale ({ 962, row2 }, smallKnob, 2.36f, { "-12", "-6", "0", "+6", "+12" }, 2, 8.5f));
    drawPrinted (g, "OUTPUT", { 912, lab2, 100, 16 }, panelFont (10.5f, true), ink);

    drawKnobScale (g, scale ({ 1052, row2 - 26 }, 60, 2.36f, { "DRY", "", "", "", "WET" }, 1, 7.5f));
    drawPrinted (g, "MIX", { 1032, (float) row2 - 76, 40, 12 }, panelFont (9.5f, true), ink);
    drawPrinted (g, "POWER", { 1006, (float) row2 + 66, 60, 12 }, panelFont (9, true), ink);

    drawPrinted (g, String::fromUTF8 ("SERIAL  N\xc2\xb0  1951-0001"), { 84, 446, 220, 14 }, panelFont (8, true), ink.withAlpha (0.45f), Justification::centredLeft);
    drawPrinted (g, "SWELL-AUDIO  -  FRANCE", { 790, 446, 200, 14 }, panelFont (8, true), ink.withAlpha (0.45f), Justification::centredRight);

    for (auto pt : { Point<float> (68, 453), Point<float> (1112, 453) })
        drawScrew (g, pt, 5.0f, pt.x * 0.011f + pt.y * 0.02f, true);
}
