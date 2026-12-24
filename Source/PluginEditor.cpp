#include "PluginEditor.h"
#include <BinaryData.h>

// ───────── 色の一覧(色を変えたいときは、ここだけ直せば大丈夫です) ─────────
namespace colour
{
const juce::Colour ink        { 0xff042f4d };   // 濃い文字
const juce::Colour white      { 0xffffffff };
const juce::Colour glow       { 0xff5ae1ff };   // 選択中の光
const juce::Colour titleBlue  { 0xff012c55 };   // 題字のふち
const juce::Colour glassTop   { 0xb8ffffff };   // 半透明の窓
const juce::Colour glassLow   { 0x8cbee4ff };
const juce::Colour glassEdge  { 0xa60a325a };
const juce::Colour cardTop    { 0xffffffff };   // コードのカード
const juce::Colour cardLow    { 0xffa9dbf8 };
const juce::Colour onTop      { 0xfff4ffd2 };   // いま鳴っているカード
const juce::Colour onLow      { 0xff7ccc1c };
const juce::Colour dotOn      { 0xff10a6ea };
const juce::Colour dotDeep    { 0xff04477f };
const juce::Colour panelDark  { 0xff0a2c48 };   // テンポの表示窓
const juce::Colour panelText  { 0xffbdf6ff };
const juce::Colour learn      { 0xffff8a1f };   // MIDI LEARN の目印
const juce::Colour orb[6]     { juce::Colour (0xff0a8fd8), juce::Colour (0xff0fb59a), juce::Colour (0xfff59a08),
                                juce::Colour (0xffe4602f), juce::Colour (0xff6b5fe0), juce::Colour (0xff58b81a) };
}

namespace
{
using Rect = juce::Rectangle<float>;

juce::Font font (float size) { return juce::Font (juce::FontOptions ("Segoe UI", size, juce::Font::bold)); }

// ── 画面の配置 ──
const Rect kPlay   { 42, 479, 66, 66 };
const Rect kTempo  { 122, 484, 118, 44 };
const Rect kWindow { 26, 196, 590, 184 };
const Rect kLearn  { 700, 22, 118, 30 };
const Rect kReset  { 826, 22, 108, 30 };
const Rect kBuiltIn{ 122, 531, 118, 20 };

struct Knob { int param; Rect area; };
const Knob kKnobs[] = {
    { mnm::p_sparkle, { 290, 474, 50, 50 } }, { mnm::p_water, { 397, 474, 50, 50 } }, { mnm::p_air,  { 504, 474, 50, 50 } },
    { mnm::p_swing,   { 611, 474, 50, 50 } }, { mnm::p_room,  { 718, 474, 50, 50 } }, { mnm::p_volume, { 825, 474, 50, 50 } } };

Rect orbRect (int i)  { return { 43.0f + 96.0f * (float) i, 98, 62, 62 }; }
Rect cardRect (int i) { return { 46.0f + 139.0f * (float) i, 236, 133, 66 }; }

void gloss (juce::Graphics& g, Rect r, juce::Colour top, juce::Colour bottom, float corner)
{
    juce::ColourGradient grad (top, r.getX(), r.getY(), bottom.brighter (0.5f), r.getX(), r.getBottom(), false);
    grad.addColour (0.48, top.interpolatedWith (bottom, 0.35f));
    grad.addColour (0.52, bottom);
    g.setGradientFill (grad);
    g.fillRoundedRectangle (r, corner);
}

void glass (juce::Graphics& g, Rect r, float corner)
{
    juce::DropShadow (juce::Colour (0x66001e46), 16, { 0, 6 }).drawForRectangle (g, r.toNearestInt());
    g.setGradientFill (juce::ColourGradient (colour::glassTop, r.getTopLeft(), colour::glassLow, r.getBottomRight(), false));
    g.fillRoundedRectangle (r, corner);
    g.setColour (colour::glassEdge); g.drawRoundedRectangle (r, corner, 1.0f);
    g.setColour (colour::white.withAlpha (0.9f)); g.drawRoundedRectangle (r.reduced (1.5f), corner - 1.0f, 1.0f);
}

void outlined (juce::Graphics& g, const juce::String& text, Rect r, float size, juce::Colour fill, juce::Colour edge, juce::Justification just, float kerning = 0.0f)
{
    g.setFont (font (size).withExtraKerningFactor (kerning));
    g.setColour (edge.withAlpha (0.55f));
    for (int dx = -1; dx <= 1; ++dx)
        for (int dy = -1; dy <= 2; ++dy)
            g.drawText (text, r.translated ((float) dx, (float) dy), just, false);
    g.setColour (fill);
    g.drawText (text, r, just, false);
}

void orbIcon (juce::Graphics& g, int i, Rect r)
{
    static const char* paths[6] = {
        "M14 21H48V43H14Z M23 21V43 M31 21V43 M39 21V43", "M16 24V46 M26 27V43 M36 29V41 M46 31V39 M18 14L32 23",
        "M15 22H47 M19 32H43 M23 42H39", "M33 36L48 19 M44 16L51 23 M14 40C14 27 34 27 34 40C34 53 14 53 14 40Z",
        "M13 32Q19 14 25 32T37 32T49 32", "M17 26Q31 14 45 26Q31 38 17 26V39Q31 52 45 39V26" };
    auto p = juce::Drawable::parseSVGPath (paths[i]);
    p.applyTransform (juce::AffineTransform::translation (r.getX(), r.getY()));
    g.setColour (colour::white);
    g.strokePath (p, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

struct Look : juce::LookAndFeel_V4
{
    Look()
    {
        setColour (juce::ComboBox::textColourId, colour::ink);
        setColour (juce::ComboBox::arrowColourId, colour::ink);
        setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xfff2fbff));
        setColour (juce::PopupMenu::textColourId, colour::ink);
        setColour (juce::PopupMenu::headerTextColourId, colour::dotOn);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, colour::dotOn);
        setColour (juce::PopupMenu::highlightedTextColourId, colour::white);
    }
    juce::Font getComboBoxFont (juce::ComboBox&) override { return font (14.0f); }
    juce::Font getPopupMenuFont() override { return font (15.0f); }
    void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox&) override
    {
        const Rect r (0.5f, 0.5f, (float) w - 1, (float) h - 1);
        g.setColour (colour::white.withAlpha (0.85f)); g.fillRoundedRectangle (r, 5);
        g.setColour (colour::glassEdge); g.drawRoundedRectangle (r, 5, 1);
        juce::Path p; const float x = (float) w - 14, y = (float) h * 0.5f;
        p.addTriangle (x - 5, y - 2.5f, x + 5, y - 2.5f, x, y + 3.5f);
        g.setColour (colour::ink); g.fillPath (p);
    }
};
} // namespace

MinamoView::MinamoView (MinamoProcessor& p) : processor (p)
{
    background = juce::ImageCache::getFromMemory (BinaryData::bg_jpg, BinaryData::bg_jpgSize);

    juce::String category;
    int id = 1;
    for (const auto& pr : mnm::kProgressions)
    {
        if (category != pr.category) { category = pr.category; chords.addSectionHeading (category); }
        chords.addItem (pr.name, id++);
    }
    id = 1;
    for (const auto& r : mnm::kRhythms) rhythm.addItem (r.name, id++);

    chords.setBounds (38, 201, 190, 22);
    rhythm.setBounds (236, 201, 160, 22);
    chords.setTitle ("Chords"); rhythm.setTitle ("Rhythm");
    addAndMakeVisible (chords);
    addAndMakeVisible (rhythm);
    chordsLink = std::make_unique<juce::ComboBoxParameterAttachment> (*processor.state.getParameter ("progression"), chords);
    rhythmLink = std::make_unique<juce::ComboBoxParameterAttachment> (*processor.state.getParameter ("rhythm"), rhythm);
    for (size_t i = 0; i < knobs.size(); ++i)
    {
        auto& s = knobs[i];
        s.setSliderStyle (juce::Slider::RotaryVerticalDrag);
        s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        s.setAlpha (0.0f);
        s.setTitle (mnm::kParams[kKnobs[i].param].label);
        s.setBounds (kKnobs[i].area.toNearestInt());
        addAndMakeVisible (s);
        knobLinks[i] = std::make_unique<juce::SliderParameterAttachment> (*processor.state.getParameter (mnm::kParams[kKnobs[i].param].id), s);
    }
    setSize (960, 640);
    startTimerHz (30);
}

void MinamoView::timerCallback() { repaint(); }

juce::String MinamoView::mappingText (int target) const
{
    auto& map = processor.getMidiMap();
    if (processor.getLearnTarget() == target) return "WAIT...";
    if (target >= kLearnAction)
    {
        const int note = map.noteFor (target - kLearnAction);
        return note < 0 ? "NOTE -" : juce::MidiMessage::getMidiNoteName (note, true, true, 3);
    }
    const int cc = map.ccFor (target);
    return cc < 0 ? "CC -" : "CC " + juce::String (cc);
}

void MinamoView::paint (juce::Graphics& g)
{
    g.drawImage (background, getLocalBounds().toFloat());

    outlined (g, "MINAMO", { 26, 12, 320, 52 }, 50, colour::white, colour::titleBlue, juce::Justification::centredLeft, 0.1f);
    outlined (g, "LOUNGE & BOSSA SYNTH", { 30, 66, 320, 18 }, 13, colour::white, colour::titleBlue, juce::Justification::centredLeft, 0.2f);

    // 楽器の丸いボタン(このバージョンで音が出るのは E.PIANO と PERC)
    const char* names[6] = { "E.PIANO", "VIBES", "MARIMBA", "NYLON GTR", "BASS", "PERC" };
    for (int i = 0; i < 6; ++i)
    {
        const auto r = orbRect (i);
        const bool available = i == 0 || i == 5;
        const bool on = available && processor.value (i == 0 ? mnm::p_keysOn : mnm::p_percOn) > 0.5f;
        if (on)
            for (int k = 6; k > 0; --k) { g.setColour (colour::glow.withAlpha (0.12f)); g.fillEllipse (r.expanded ((float) k * 1.6f)); }
        const auto base = available ? colour::orb[i] : colour::orb[i].withSaturation (0.3f);
        juce::ColourGradient grad (base.brighter (1.4f), r.getCentreX(), r.getBottom(), base.darker (0.7f), r.getCentreX(), r.getY(), false);
        grad.addColour (0.5, base);
        g.setGradientFill (grad); g.fillEllipse (r);
        g.setColour (colour::white.withAlpha (on ? 1.0f : 0.8f)); g.drawEllipse (r, on ? 3.0f : 1.0f);
        orbIcon (g, i, r);
        g.setColour (colour::white.withAlpha (0.45f)); g.fillEllipse (r.getX() + 9, r.getY() + 3, r.getWidth() - 18, 23);
        outlined (g, names[i], { r.getX() - 17, 164, 96, 16 }, 12, colour::white, colour::titleBlue, juce::Justification::centred);
        outlined (g, available ? (on ? "ON" : "OFF") : "SOON", { r.getX() - 17, 179, 96, 13 }, 10, colour::white, colour::titleBlue, juce::Justification::centred);
    }

    // 昔のパソコン風の窓
    glass (g, kWindow, 9);
    g.setColour (colour::white.withAlpha (0.88f)); g.fillRoundedRectangle ({ 34, 228, 574, 144 }, 3);

    const int step = processor.shownStep, bar = processor.shownBar;
    const auto& progression = mnm::kProgressions[juce::jlimit (0, mnm::kNumProgressions - 1, juce::roundToInt (processor.value (mnm::p_progression)))];
    for (int i = 0; i < 4; ++i)
    {
        const auto r = cardRect (i);
        const bool on = bar == i;
        gloss (g, r, on ? colour::onTop : colour::cardTop, on ? colour::onLow : colour::cardLow, 7);
        g.setColour (on ? colour::onLow.darker (0.5f) : colour::dotOn.darker (0.2f)); g.drawRoundedRectangle (r, 7, 1);
        g.setColour (colour::ink); g.setFont (font (24));
        g.drawText (progression.chords[i].name, r, juce::Justification::centred, false);
    }

    const auto& pattern = mnm::kRhythms[juce::jlimit (0, mnm::kNumRhythms - 1, juce::roundToInt (processor.value (mnm::p_rhythm)))];
    const int barStart = step >= 16 ? 16 : 0;
    for (int i = 0; i < 16; ++i)
    {
        const Rect r (49.0f + 34.8f * (float) i, 320, 26, 26);
        const bool hit = pattern.rim[barStart + i] != '.';
        const bool now = step >= 0 && step % 16 == i;
        juce::ColourGradient grad (hit ? juce::Colour (0xffc4fbff) : colour::white, r.getCentreX(), r.getBottom(),
                                   hit ? colour::dotDeep : juce::Colour (0xff8fb4cc), r.getCentreX(), r.getY(), false);
        grad.addColour (0.5, hit ? colour::dotOn : juce::Colour (0xffd3e9f5));
        g.setGradientFill (grad); g.fillEllipse (r);
        if (now) { g.setColour (colour::onLow); g.drawEllipse (r.expanded (2), 3); }
    }
    g.setColour (colour::ink); g.setFont (font (11));
    g.drawText ("rim pattern  -  click a chord to hear it", Rect (46, 352, 400, 16), juce::Justification::centredLeft, false);

    // 下の再生バー
    glass (g, { 26, 468, 908, 88 }, 12);
    const bool host = processor.hostPlaying;
    const bool playing = host || processor.value (mnm::p_play) > 0.5f;
    {
        juce::ColourGradient grad (juce::Colour (0xffaef4ff), kPlay.getCentreX(), kPlay.getBottom(), juce::Colour (0xff04356e), kPlay.getCentreX(), kPlay.getY(), false);
        grad.addColour (0.5, playing ? juce::Colour (0xff58b81a) : juce::Colour (0xff1488e0));
        g.setGradientFill (grad); g.fillEllipse (kPlay);
        g.setColour (colour::white); g.drawEllipse (kPlay.reduced (1), 3);
        const auto c = kPlay.getCentre();
        if (playing) g.fillRect (Rect (c.x - 11, c.y - 11, 22, 22));
        else { juce::Path t; t.addTriangle (c.x - 9, c.y - 14, c.x - 9, c.y + 14, c.x + 15, c.y); g.fillPath (t); }
        g.setColour (colour::white.withAlpha (0.4f)); g.fillEllipse (kPlay.getX() + 10, kPlay.getY() + 4, 46, 22);
    }
    g.setColour (colour::panelDark); g.fillRoundedRectangle (kTempo, 5);
    g.setColour (colour::white.withAlpha (0.9f)); g.drawRoundedRectangle (kTempo, 5, 1);
    const double hostBpm = processor.hostTempo;
    g.setColour (colour::panelText); g.setFont (font (19));
    g.drawText (juce::String (juce::roundToInt (hostBpm > 0 ? hostBpm : (double) processor.value (mnm::p_tempo))) + " BPM",
                kTempo.withTrimmedBottom (14), juce::Justification::centred, false);
    g.setFont (font (10));
    g.drawText (hostBpm > 0 ? (host ? "DAW PLAYING" : "DAW TEMPO") : "DRAG TO CHANGE", kTempo.withTrimmedTop (27), juce::Justification::centred, false);

    const bool builtIn = processor.value (mnm::p_seqSound) > 0.5f;
    g.setColour (builtIn ? colour::dotOn : colour::white.withAlpha (0.85f)); g.fillRoundedRectangle (kBuiltIn, 10);
    g.setColour (builtIn ? colour::white : colour::ink); g.setFont (font (10));
    g.drawText (builtIn ? "BUILT-IN SOUND ON" : "BUILT-IN SOUND OFF", kBuiltIn, juce::Justification::centred, false);

    for (const auto& k : kKnobs)
    {
        const auto r = k.area; const auto c = r.getCentre();
        const float v = processor.value (k.param);
        const float angle = juce::MathConstants<float>::pi * (-0.75f + 1.5f * v);
        g.setColour (juce::Colour (0xff2c6f9e)); g.fillEllipse (r);
        g.setColour (juce::Colour (0xffdff3ff)); g.fillEllipse (r.reduced (3));
        g.setColour (juce::Colour (0xffb4dcf4)); g.fillEllipse (r.reduced (6));
        g.setColour (colour::white); g.fillEllipse (r.getX() + 9, r.getY() + 5, r.getWidth() - 18, 18);
        const Rect dot (c.x + 14 * std::sin (angle) - 4.5f, c.y - 14 * std::cos (angle) - 4.5f, 9, 9);
        g.setColour (colour::glow); g.fillEllipse (dot);
        g.setColour (colour::dotDeep); g.drawEllipse (dot, 1.5f);
        outlined (g, mnm::kParams[k.param].label, { r.getX() - 25, 529, 100, 18 }, 11, colour::ink, colour::white, juce::Justification::centred);
    }

    // MIDI LEARN
    for (auto [r, text, lit] : { std::tuple<Rect, const char*, bool> { kLearn, "MIDI LEARN", learning }, { kReset, "RESET MAP", false } })
    {
        gloss (g, r, colour::cardTop, lit ? colour::learn : colour::cardLow, 15);
        g.setColour (colour::glassEdge); g.drawRoundedRectangle (r, 15, 1);
        g.setColour (colour::ink); g.setFont (font (12));
        g.drawText (text, r, juce::Justification::centred, false);
    }

    // 鍵盤
    for (int i = 0; i < 21; ++i)
    {
        static constexpr int white[7] = { 0, 2, 4, 5, 7, 9, 11 };
        const Rect r (180.0f + 28.6f * (float) i, 566, 27, 64);
        const bool down = processor.keyboardState.isNoteOnForChannels (0xffff, 48 + 12 * (i / 7) + white[i % 7]);
        g.setColour (down ? colour::glow : colour::white.withAlpha (0.96f)); g.fillRoundedRectangle (r, 4);
    }
    for (int i = 0; i < 20; ++i)
    {
        static constexpr int black[7] = { 1, 3, -1, 6, 8, 10, -1 };
        if (black[i % 7] < 0) continue;
        const Rect r (180.0f + 28.6f * (float) i + 18.5f, 566, 18, 39);
        const bool down = processor.keyboardState.isNoteOnForChannels (0xffff, 48 + 12 * (i / 7) + black[i % 7]);
        g.setGradientFill (juce::ColourGradient (down ? colour::glow : juce::Colour (0xff04182b), r.getX(), r.getY(), juce::Colour (0xff1a5c8c), r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle (r, 3);
    }
}

void MinamoView::paintOverChildren (juce::Graphics& g)
{
    if (! learning) return;
    auto tag = [&] (Rect r, int target)
    {
        g.setColour (processor.getLearnTarget() == target ? colour::learn : colour::panelDark.withAlpha (0.92f));
        g.fillRoundedRectangle (r, 6);
        g.setColour (colour::white); g.setFont (font (11));
        g.drawText (mappingText (target), r, juce::Justification::centred, false);
    };
    for (const auto& k : kKnobs) tag (k.area.withSizeKeepingCentre (56, 20), k.param);
    for (int i = 0; i < 4; ++i) tag (cardRect (i).withSizeKeepingCentre (70, 20).translated (0, 22), kLearnAction + i);
    tag (kPlay.withSizeKeepingCentre (60, 20), kLearnAction + 4);
    outlined (g, "Click a knob, chord or PLAY, then move a knob / hit a pad. Right-click to remove.",
              { 26, 388, 590, 18 }, 12, colour::white, colour::titleBlue, juce::Justification::centredLeft);
}

bool MinamoView::learnClick (int target, const juce::MouseEvent& e)
{
    if (! learning) return false;
    if (e.mods.isPopupMenu()) { processor.getMidiMap().remove (target); processor.setLearnTarget (-1); }
    else processor.setLearnTarget (processor.getLearnTarget() == target ? -1 : target);
    return true;
}

int MinamoView::noteAt (juce::Point<int> pos) const
{
    const auto p = pos.toFloat();
    static constexpr int white[7] = { 0, 2, 4, 5, 7, 9, 11 };
    static constexpr int black[7] = { 1, 3, -1, 6, 8, 10, -1 };
    for (int i = 0; i < 20; ++i)
        if (black[i % 7] >= 0 && Rect (180.0f + 28.6f * (float) i + 18.5f, 566, 18, 39).contains (p))
            return 48 + 12 * (i / 7) + black[i % 7];
    for (int i = 0; i < 21; ++i)
        if (Rect (180.0f + 28.6f * (float) i, 566, 28.6f, 64).contains (p))
            return 48 + 12 * (i / 7) + white[i % 7];
    return -1;
}

void MinamoView::releaseKey()
{
    if (heldKey >= 0) processor.keyboardState.noteOff (1, heldKey, 0.0f);
    heldKey = -1;
}

void MinamoView::mouseDown (const juce::MouseEvent& e)
{
    const auto p = e.position;
    auto toggle = [&] (int param) { processor.setValue (param, processor.value (param) > 0.5f ? 0.0f : 1.0f); };

    if (kLearn.contains (p))
    {
        learning = ! learning; processor.setLearnTarget (-1);
        for (auto& s : knobs) s.setInterceptsMouseClicks (! learning, false);   // LEARN 中は画面が受け取る
        return;
    }
    if (kReset.contains (p)) { processor.getMidiMap().clear(); processor.setLearnTarget (-1); return; }
    for (const auto& k : kKnobs)
        if (k.area.contains (p)) { learnClick (k.param, e); return; }
    for (int i = 0; i < 4; ++i)
        if (cardRect (i).contains (p)) { if (! learnClick (kLearnAction + i, e)) processor.playChordFromUi (i); return; }
    if (kPlay.contains (p)) { if (! learnClick (kLearnAction + 4, e)) toggle (mnm::p_play); return; }
    if (orbRect (0).contains (p)) { toggle (mnm::p_keysOn); return; }
    if (orbRect (5).contains (p)) { toggle (mnm::p_percOn); return; }
    if (kBuiltIn.contains (p)) { toggle (mnm::p_seqSound); return; }
    if (kTempo.contains (p)) { draggingTempo = true; dragStartTempo = processor.value (mnm::p_tempo); return; }
    heldKey = noteAt (e.getPosition());
    if (heldKey >= 0) processor.keyboardState.noteOn (1, heldKey, 0.8f);
}

void MinamoView::mouseDrag (const juce::MouseEvent& e)
{
    if (draggingTempo)
    {
        processor.setValue (mnm::p_tempo, juce::jlimit (60.0f, 200.0f, dragStartTempo - (float) e.getDistanceFromDragStartY() * 0.5f));
        return;
    }
    if (heldKey >= 0)
    {
        const int note = noteAt (e.getPosition());
        if (note >= 0 && note != heldKey) { releaseKey(); heldKey = note; processor.keyboardState.noteOn (1, note, 0.8f); }
    }
}

void MinamoView::mouseUp (const juce::MouseEvent&) { draggingTempo = false; releaseKey(); }

MinamoEditor::MinamoEditor (MinamoProcessor& p) : AudioProcessorEditor (p)
{
    look = std::make_unique<Look>();
    setLookAndFeel (look.get());
    view = std::make_unique<MinamoView> (p);
    addAndMakeVisible (*view);
    setResizable (true, true);
    setResizeLimits (720, 480, 1920, 1280);
    getConstrainer()->setFixedAspectRatio (1.5);
    setSize (960, 640);
}

MinamoEditor::~MinamoEditor() { view.reset(); setLookAndFeel (nullptr); }

void MinamoEditor::resized()
{
    if (view != nullptr) view->setTransform (juce::AffineTransform::scale ((float) getWidth() / 960.0f));
}
