#include "PluginEditor.h"
#include <BinaryData.h>

using namespace ui;

namespace
{
using Rect = juce::Rectangle<float>;

// ── 画面の配置 ──
const Rect kPlay   { 42, 479, 66, 66 };
const Rect kTempo  { 122, 484, 118, 44 };
const Rect kWindow { 26, 196, 590, 184 };
const Rect kLearn  { 700, 22, 118, 30 };
const Rect kTabPlay { 332, 16, 66, 28 };
const Rect kTabEdit { 402, 16, 66, 28 };
const Rect kTabMix  { 472, 16, 66, 28 };
const Rect kMidi    { 550, 16, 130, 28 };
// EDIT / MIX 画面では、題字の右に詰めて置く
const Rect kTabPlayE { 196, 16, 60, 28 };
const Rect kTabEditE { 260, 16, 60, 28 };
const Rect kTabMixE  { 324, 16, 60, 28 };
const Rect kMidiE    { 810, 12, 132, 36 };
// PLAY 画面の A/B
const Rect kParts { 656, 100, 278, 82 };
const Rect kPartA { 668, 128, 38, 26 };
const Rect kPartB { 710, 128, 38, 26 };
const Rect kBarE     { 18, 584, 924, 48 };
const Rect kPlayE    { 28, 589, 38, 38 };
const Rect kTempoE   { 74, 589, 84, 38 };
const Rect kPrevPage { 420, 352, 26, 16 };
const Rect kNextPage { 560, 352, 26, 16 };
const Rect kArpPanel { 26, 390, 590, 68 };
Rect knobRect (int i, bool editing) { if (i == 7) return { 560, 396, 44, 44 }; return editing ? Rect (170.0f + 108.0f * (float) i, 592, 32, 32) : Rect (268.0f + 92.0f * (float) i, 474, 50, 50); }
const Rect kReset  { 826, 22, 108, 30 };
const Rect kBuiltIn{ 122, 531, 118, 20 };

const int kKnobParam[8] = { mnm::p_sparkle, mnm::p_water, mnm::p_air, mnm::p_swing, mnm::p_human, mnm::p_room, mnm::p_volume, mnm::p_arpHold };

Rect orbRect (int i)  { return { 43.0f + 96.0f * (float) i, 98, 62, 62 }; }
Rect nameRect (int i) { return { 34.0f + 96.0f * (float) i, 163, 80, 16 }; }
const int kOrbParam[6] = { mnm::p_keysOn, mnm::p_vibesOn, mnm::p_marimbaOn, mnm::p_gtrOn, mnm::p_bassOn, mnm::p_percOn };
Rect cardRect (int i) { return { 46.0f + 139.0f * (float) i, 236, 133, 66 }; }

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
        setColour (juce::TextEditor::backgroundColourId, colour::white.withAlpha (0.9f));
        setColour (juce::TextEditor::textColourId, colour::ink);
        setColour (juce::TextEditor::outlineColourId, colour::glassEdge);
        setColour (juce::TextEditor::focusedOutlineColourId, colour::dotOn);
        setColour (juce::CaretComponent::caretColourId, colour::ink);
        setColour (juce::ListBox::backgroundColourId, colour::white.withAlpha (0.7f));
        setColour (juce::ComboBox::arrowColourId, colour::ink);
        setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xfff2fbff));
        setColour (juce::PopupMenu::textColourId, colour::ink);
        setColour (juce::PopupMenu::headerTextColourId, colour::dotOn);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, colour::dotOn);
        setColour (juce::PopupMenu::highlightedTextColourId, colour::white);
    }
    juce::Font getComboBoxFont (juce::ComboBox& box) override { return font (box.getWidth() < 100 ? 12.5f : 14.0f); }
    void positionComboBoxText (juce::ComboBox& box, juce::Label& label) override
    {
        label.setBounds (1, 1, box.getWidth() - 22, box.getHeight() - 2);
        label.setFont (getComboBoxFont (box));
    }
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

MinamoView::MinamoView (MinamoProcessor& p) : processor (p), editView (p), mixView (p)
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

    fillKeyBox (keyBox);
    keyBox.setBounds (404, 201, 160, 22);
    addAndMakeVisible (keyBox);
    keyLink = std::make_unique<juce::ComboBoxParameterAttachment> (*processor.state.getParameter ("key"), keyBox);
    ui::fillArpBox (arpBox);
    for (int i = 0; i < mnm::kNumArpRates; ++i) rateBox.addItem (juce::String ("Speed ") + mnm::kArpRateNames[i], i + 1);
    for (int i = 0; i < mnm::kNumArpRanges; ++i) rangeBox.addItem (mnm::kArpRangeNames[i], i + 1);
    rateBox.setTitle ("Arpeggio speed"); rangeBox.setTitle ("Arpeggio range");
    arpBox.setBounds (38, 424, 222, 24); rateBox.setBounds (268, 424, 130, 24); rangeBox.setBounds (406, 424, 90, 24);
    for (auto* c : { &arpBox, &rateBox, &rangeBox }) addAndMakeVisible (*c);
    arpLink = std::make_unique<juce::ComboBoxParameterAttachment> (*processor.state.getParameter ("arp"), arpBox);
    rateLink = std::make_unique<juce::ComboBoxParameterAttachment> (*processor.state.getParameter ("arpRate"), rateBox);
    rangeLink = std::make_unique<juce::ComboBoxParameterAttachment> (*processor.state.getParameter ("arpRange"), rangeBox);
    chords.setBounds (38, 201, 190, 22);
    rhythm.setBounds (236, 201, 160, 22);
    chords.setTitle ("Chords"); rhythm.setTitle ("Rhythm");
    addAndMakeVisible (chords);
    addAndMakeVisible (rhythm);
    chordsLink = std::make_unique<juce::ComboBoxParameterAttachment> (*processor.state.getParameter ("progression"), chords);
    rhythmLink = std::make_unique<juce::ComboBoxParameterAttachment> (*processor.state.getParameter ("rhythm"), rhythm);
    addChildComponent (editView);
    addChildComponent (mixView);
    for (int i = 0; i < mnm::kNumForms; ++i) formBox.addItem (mnm::kForms[i].name, i + 1);
    formBox.setTitle ("Song form");
    formBox.setBounds (756, 129, 168, 24);
    addAndMakeVisible (formBox);
    formLink = std::make_unique<juce::ComboBoxParameterAttachment> (*processor.state.getParameter ("form"), formBox);
    for (size_t i = 0; i < knobs.size(); ++i)
    {
        auto& k = knobs[i];
        k.setSliderStyle (juce::Slider::RotaryVerticalDrag);
        k.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        k.setAlpha (0.0f);
        k.setTitle (mnm::kParams[kKnobParam[i]].label);
        addAndMakeVisible (k);
        knobLinks[i] = std::make_unique<juce::SliderParameterAttachment> (*processor.state.getParameter (mnm::kParams[kKnobParam[i]].id), k);
    }
    setSize (960, 640);
    setScreen (0);
    startTimerHz (30);
}

void MinamoView::setScreen (int next)
{
    screen = next;
    const bool compact = screen != 0;
    learning = false; processor.setLearnTarget (-1);
    mixView.leave();
    for (auto* c : { &rhythm, &keyBox, &arpBox, &rateBox, &rangeBox, &formBox }) c->setVisible (screen == 0);
    chords.setVisible (screen != 2);
    if (screen == 1) chords.setBounds (396, 16, 170, 28); else chords.setBounds (38, 201, 190, 22);
    editView.setVisible (screen == 1);
    mixView.setVisible (screen == 2);
    if (screen == 2) mixView.reloadList();
    for (size_t i = 0; i < knobs.size(); ++i)
    {
        knobs[i].setBounds (knobRect ((int) i, compact).toNearestInt());
        knobs[i].setInterceptsMouseClicks (true, false);
        knobs[i].toFront (false);
        knobs[i].setVisible (! (compact && i == 7));
    }
    chords.toFront (false);
    repaint();
}

// PLAY 画面に出す4枚のコード(再生中は、鳴っている所を追いかける)
int MinamoView::chordPage (const mnm::Song& song) const
{
    const int pages = juce::jmax (1, (song.count + 3) / 4);
    const int step = processor.shownStep;
    const int playing = step >= 0 ? song.blockAt (step) : -1;
    return playing >= 0 ? playing / 4 : juce::jlimit (0, pages - 1, page);
}

void MinamoView::timerCallback() { if (screen == 1) editView.refresh(); if (screen == 2) mixView.refresh(); repaint(); }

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

    const bool hostNow = processor.hostPlaying;
    const bool playingNow = hostNow || processor.value (mnm::p_play) > 0.5f;
    const double hostBpm = processor.hostTempo;
    const juce::String bpmText = juce::String (juce::roundToInt (hostBpm > 0 ? hostBpm : (double) processor.value (mnm::p_tempo))) + " BPM";
    auto drawPlay = [&] (Rect r)
    {
        juce::ColourGradient grad (juce::Colour (0xffaef4ff), r.getCentreX(), r.getBottom(), juce::Colour (0xff04356e), r.getCentreX(), r.getY(), false);
        grad.addColour (0.5, playingNow ? juce::Colour (0xff58b81a) : juce::Colour (0xff1488e0));
        g.setGradientFill (grad); g.fillEllipse (r);
        g.setColour (colour::white); g.drawEllipse (r.reduced (1), 3);
        const auto c = r.getCentre(); const float u = r.getWidth() / 66.0f;
        if (playingNow) g.fillRect (Rect (c.x - 11 * u, c.y - 11 * u, 22 * u, 22 * u));
        else { juce::Path t; t.addTriangle (c.x - 9 * u, c.y - 14 * u, c.x - 9 * u, c.y + 14 * u, c.x + 15 * u, c.y); g.fillPath (t); }
        g.setColour (colour::white.withAlpha (0.4f)); g.fillEllipse (r.getX() + 10 * u, r.getY() + 4 * u, 46 * u, 22 * u);
    };
    auto drawKnobs = [&]
    {
        for (int i = 0; i < (screen != 0 ? 7 : 8); ++i)
        {
            const auto r = knobRect (i, screen != 0); const auto c = r.getCentre(); const float u = r.getWidth() / 50.0f;
            const float angle = juce::MathConstants<float>::pi * (-0.75f + 1.5f * processor.value (kKnobParam[i]));
            g.setColour (juce::Colour (0xff2c6f9e)); g.fillEllipse (r);
            g.setColour (juce::Colour (0xffdff3ff)); g.fillEllipse (r.reduced (3 * u));
            g.setColour (juce::Colour (0xffb4dcf4)); g.fillEllipse (r.reduced (6 * u));
            g.setColour (colour::white); g.fillEllipse (r.getX() + 9 * u, r.getY() + 5 * u, r.getWidth() - 18 * u, 18 * u);
            const Rect dot (c.x + 14 * u * std::sin (angle) - 4.5f * u, c.y - 14 * u * std::cos (angle) - 4.5f * u, 9 * u, 9 * u);
            g.setColour (colour::glow); g.fillEllipse (dot);
            g.setColour (colour::dotDeep); g.drawEllipse (dot, 1.5f);
            const juce::String label (mnm::kParams[kKnobParam[i]].label);
            if (i == 7) ui::text (g, label, { 508, 409, 46, 18 }, 11, juce::Justification::centredRight);
            else if (screen != 0) ui::text (g, label, { r.getRight() + 5, r.getY() + 7, 70, 18 }, 10);
            else outlined (g, label, { r.getX() - 25, 529, 100, 18 }, 11, colour::ink, colour::white, juce::Justification::centred);
        }
    };

    if (screen != 0)
    {
        outlined (g, "MINAMO", { 20, 8, 180, 44 }, 33, colour::white, colour::titleBlue, juce::Justification::centredLeft, 0.06f);
        ui::button (g, kTabPlayE, "PLAY");
        ui::button (g, kTabEditE, "EDIT", screen == 1);
        ui::button (g, kTabMixE, "MIX", screen == 2);
        ui::button (g, kMidiE, "DRAG MIDI", true, 13, 18);
        ui::glass (g, kBarE, 24);
        drawPlay (kPlayE);
        ui::text (g, bpmText, kTempoE, 13, juce::Justification::centred);
        drawKnobs();
        return;
    }

    ui::button (g, kTabPlay, "PLAY", true);
    ui::button (g, kTabEdit, "EDIT");
    ui::button (g, kTabMix, "MIX");
    glass (g, kParts, 9);
    ui::text (g, "SONG PARTS", { 668, 106, 120, 18 }, 12);
    ui::button (g, kPartA, "A", processor.getEditPart() == 0, 15);
    ui::button (g, kPartB, "B", processor.getEditPart() == 1, 15);
    const int playingPart = processor.playingPart;
    ui::text (g, playingPart < 0 ? juce::String ("choose A or B to edit") : juce::String ("playing ") + (playingPart == 0 ? "A" : "B"), { 668, 159, 250, 16 }, 11);
    ui::button (g, kMidi, "DRAG MIDI", false, 12, 14);

    outlined (g, "MINAMO", { 24, 12, 306, 52 }, 46, colour::white, colour::titleBlue, juce::Justification::centredLeft, 0.1f);
    outlined (g, "LOUNGE & BOSSA SYNTH", { 30, 66, 320, 18 }, 13, colour::white, colour::titleBlue, juce::Justification::centredLeft, 0.2f);

    // 楽器の丸いボタン: 丸を押すと自動伴奏の ON/OFF、名前を押すと鍵盤で弾く音になる
    static const char* names[6] = { "E.PIANO", "VIBES", "MARIMBA", "NYLON GTR", "BASS", "PERC" };
    const int keySound = juce::roundToInt (processor.value (mnm::p_keySound));
    for (int i = 0; i < 6; ++i)
    {
        const auto r = orbRect (i);
        const bool on = processor.value (kOrbParam[i]) > 0.5f;
        if (on)
            for (int k = 6; k > 0; --k) { g.setColour (colour::glow.withAlpha (0.12f)); g.fillEllipse (r.expanded ((float) k * 1.6f)); }
        const auto base = on ? colour::orb[i] : colour::orb[i].withSaturation (0.35f);
        juce::ColourGradient grad (base.brighter (1.4f), r.getCentreX(), r.getBottom(), base.darker (0.7f), r.getCentreX(), r.getY(), false);
        grad.addColour (0.5, base);
        g.setGradientFill (grad); g.fillEllipse (r);
        g.setColour (colour::white.withAlpha (on ? 1.0f : 0.8f)); g.drawEllipse (r, on ? 3.0f : 1.0f);
        orbIcon (g, i, r);
        g.setColour (colour::white.withAlpha (0.45f)); g.fillEllipse (r.getX() + 9, r.getY() + 3, r.getWidth() - 18, 23);
        const bool keys = i == keySound;
        if (keys) { g.setColour (colour::panelDark.withAlpha (0.9f)); g.fillRoundedRectangle (nameRect (i), 8); }
        outlined (g, names[i], nameRect (i), 12, colour::white, colour::titleBlue, juce::Justification::centred);
        outlined (g, juce::String (on ? "AUTO ON" : "AUTO OFF") + (keys ? " / KEYS" : ""), { r.getX() - 17, 180, 96, 13 }, 10, colour::white, colour::titleBlue, juce::Justification::centred);
    }

    // 昔のパソコン風の窓
    glass (g, kWindow, 9);
    g.setColour (colour::white.withAlpha (0.88f)); g.fillRoundedRectangle ({ 34, 228, 574, 144 }, 3);

    const int step = processor.shownStep;
    const auto song = processor.getSong();
    showKey (keyBox, song);
    const int shownPage = chordPage (song);
    const int playing = step >= 0 ? song.blockAt (step) : -1;
    for (int i = 0; i < 4; ++i)
    {
        const int index = shownPage * 4 + i;
        const auto r = cardRect (i);
        const bool on = playing == index && index >= 0;
        gloss (g, r, on ? colour::onTop : colour::cardTop, on ? colour::onLow : colour::cardLow, 7);
        g.setColour (on ? colour::onLow.darker (0.5f) : colour::dotOn.darker (0.2f)); g.drawRoundedRectangle (r, 7, 1);
        g.setColour (colour::ink); g.setFont (font (24));
        if (index < song.count) g.drawFittedText (song.blocks[(size_t) index].chord.name(), r.toNearestInt().reduced (4, 0), juce::Justification::centred, 1, 0.6f);
    }

    const int perBar = song.stepsPerBar();
    const int barStart = step >= 0 ? (step / perBar) * perBar : 0;
    const float gap = 556.8f / (float) perBar;
    for (int i = 0; i < perBar; ++i)
    {
        const float d = juce::jmin (26.0f, gap - 4.0f);
        const Rect r (45.0f + gap * (float) i + (gap - d) * 0.5f, 333.0f - d * 0.5f, d, d);
        const bool hit = song.lanes[mnm::laneRim][(size_t) (barStart + i)] != 0;
        const bool now = step >= 0 && step % perBar == i;
        juce::ColourGradient grad (hit ? juce::Colour (0xffc4fbff) : colour::white, r.getCentreX(), r.getBottom(),
                                   hit ? colour::dotDeep : juce::Colour (0xff8fb4cc), r.getCentreX(), r.getY(), false);
        grad.addColour (0.5, hit ? colour::dotOn : juce::Colour (0xffd3e9f5));
        g.setGradientFill (grad); g.fillEllipse (r);
        if (now) { g.setColour (colour::onLow); g.drawEllipse (r.expanded (2), 3); }
    }
    ui::text (g, juce::String (mnm::kTimeSigNames[song.timeSig]) + "  " + juce::String (song.bars) + " bars  -  click a chord to hear it", { 46, 352, 370, 16 }, 11);
    if (song.count > 4)
    {
        ui::button (g, kPrevPage, "<", false, 11);
        ui::text (g, juce::String (shownPage + 1) + " / " + juce::String ((song.count + 3) / 4), { 446, 352, 114, 16 }, 11, juce::Justification::centred);
        ui::button (g, kNextPage, ">", false, 11);
    }

    // 下の再生バー
    glass (g, { 26, 468, 908, 88 }, 12);
    drawPlay (kPlay);
    g.setColour (colour::panelDark); g.fillRoundedRectangle (kTempo, 5);
    g.setColour (colour::white.withAlpha (0.9f)); g.drawRoundedRectangle (kTempo, 5, 1);
    g.setColour (colour::panelText); g.setFont (font (19));
    g.drawText (bpmText, kTempo.withTrimmedBottom (14), juce::Justification::centred, false);
    g.setFont (font (10));
    g.drawText (hostBpm > 0 ? (hostNow ? "DAW PLAYING" : "DAW TEMPO") : "DRAG TO CHANGE", kTempo.withTrimmedTop (27), juce::Justification::centred, false);

    const bool builtIn = processor.value (mnm::p_seqSound) > 0.5f;
    g.setColour (builtIn ? colour::dotOn : colour::white.withAlpha (0.85f)); g.fillRoundedRectangle (kBuiltIn, 10);
    g.setColour (builtIn ? colour::white : colour::ink); g.setFont (font (10));
    g.drawText (builtIn ? "BUILT-IN SOUND ON" : "BUILT-IN SOUND OFF", kBuiltIn, juce::Justification::centred, false);

    // アルペジオの窓
    glass (g, kArpPanel, 9);
    ui::text (g, "E.PIANO ARPEGGIO", { 40, 398, 220, 18 }, 13);
    ui::text (g, processor.value (mnm::p_keysOn) < 0.5f ? "E.PIANO is AUTO OFF" : processor.value (mnm::p_arp) > 0.5f ? "replaces the E.PIANO rhythm" : "",
              { 268, 398, 232, 18 }, 10);

    drawKnobs();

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
    if (! learning || screen != 0) return;
    auto tag = [&] (Rect r, int target)
    {
        g.setColour (processor.getLearnTarget() == target ? colour::learn : colour::panelDark.withAlpha (0.92f));
        g.fillRoundedRectangle (r, 6);
        g.setColour (colour::white); g.setFont (font (11));
        g.drawText (mappingText (target), r, juce::Justification::centred, false);
    };
    for (int i = 0; i < 8; ++i) tag (knobRect (i, false).withSizeKeepingCentre (56, 20), kKnobParam[i]);
    const int first = chordPage (processor.getSong()) * 4;
    for (int i = 0; i < 4 && first + i < 8; ++i) tag (cardRect (i).withSizeKeepingCentre (70, 20).translated (0, 22), kLearnAction + actionOfChord (first + i));
    tag (kPlay.withSizeKeepingCentre (60, 20), kLearnAction + 4);
    outlined (g, "Click a knob, chord or PLAY, then move a knob / hit a pad. Right-click to remove.",
              { 340, 62, 594, 18 }, 12, colour::white, colour::titleBlue, juce::Justification::centredRight);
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

    draggingMidi = false;
    if (screen != 0)
    {
        if (kTabPlayE.contains (p)) setScreen (0);
        else if (kTabEditE.contains (p)) setScreen (1);
        else if (kTabMixE.contains (p)) setScreen (2);
        else if (kMidiE.contains (p)) draggingMidi = true;
        else if (kPlayE.contains (p)) toggle (mnm::p_play);
        else if (kTempoE.contains (p)) { draggingTempo = true; dragStartTempo = processor.value (mnm::p_tempo); }
        return;
    }
    if (kTabEdit.contains (p)) { setScreen (1); return; }
    if (kTabMix.contains (p)) { setScreen (2); return; }
    if (kPartA.contains (p)) { processor.setEditPart (0); page = 0; return; }
    if (kPartB.contains (p)) { processor.setEditPart (1); page = 0; return; }
    if (kMidi.contains (p)) { draggingMidi = true; return; }
    const auto song = processor.getSong();
    if (song.count > 4 && (kPrevPage.contains (p) || kNextPage.contains (p)))
    {
        const int pages = (song.count + 3) / 4;
        page = (chordPage (song) + (kNextPage.contains (p) ? 1 : pages - 1)) % pages;
        return;
    }
    if (kLearn.contains (p))
    {
        learning = ! learning; processor.setLearnTarget (-1);
        for (auto& s : knobs) s.setInterceptsMouseClicks (! learning, false);   // LEARN 中は画面が受け取る
        return;
    }
    if (kReset.contains (p)) { processor.getMidiMap().clear(); processor.setLearnTarget (-1); return; }
    for (int i = 0; i < 8; ++i)
        if (knobRect (i, false).contains (p)) { learnClick (kKnobParam[i], e); return; }
    for (int i = 0; i < 4; ++i)
        if (cardRect (i).contains (p))
        {
            const int index = chordPage (song) * 4 + i;
            if (index < 8 && learnClick (kLearnAction + actionOfChord (index), e)) return;
            if (index < song.count) processor.playChordFromUi (index);
            return;
        }
    if (kPlay.contains (p)) { if (! learnClick (kLearnAction + 4, e)) toggle (mnm::p_play); return; }
    for (int i = 0; i < 6; ++i)
    {
        if (orbRect (i).contains (p)) { toggle (kOrbParam[i]); return; }
        if (i < 5 && nameRect (i).contains (p)) { processor.setValue (mnm::p_keySound, (float) i); return; }
    }
    if (kBuiltIn.contains (p)) { toggle (mnm::p_seqSound); return; }
    if (kTempo.contains (p)) { draggingTempo = true; dragStartTempo = processor.value (mnm::p_tempo); return; }
    heldKey = noteAt (e.getPosition());
    if (heldKey >= 0) processor.keyboardState.noteOn (1, heldKey, 0.8f);
}

void MinamoView::mouseDrag (const juce::MouseEvent& e)
{
    if (draggingMidi)
    {
        if (e.getDistanceFromDragStart() > 6) { draggingMidi = false; ui::dragMidi (processor, *this); }
        return;
    }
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
