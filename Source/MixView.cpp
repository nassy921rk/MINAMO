#include "MixView.h"

using ui::Rect;

namespace
{
// ── 配置 ──
const Rect kMixer { 18, 58, 560, 270 }, kForm { 18, 336, 560, 238 }, kSongs { 588, 58, 354, 516 };
const Rect kLearnBox { 462, 66, 104, 22 };
const Rect kPartA { 34, 372, 56, 34 }, kPartB { 96, 372, 56, 34 }, kCopy { 414, 376, 150, 26 };
const Rect kSave { 850, 92, 80, 28 }, kLoad { 602, 522, 158, 30 }, kDeleteSong { 772, 522, 158, 30 };

float column (int i)   { return 28.0f + 91.0f * (float) i; }
Rect knobRect (int i)  { return { column (i) + 17, 150, 54, 54 }; }
Rect autoRect (int i)  { return { column (i) + 7, 236, 74, 26 }; }
Rect keysRect (int i)  { return { column (i) + 7, 270, 74, 26 }; }

const int kVolume[6] = { mnm::p_volKeys, mnm::p_volVibes, mnm::p_volMarimba, mnm::p_volGtr, mnm::p_volBass, mnm::p_volPerc };
const int kAuto[6]   = { mnm::p_keysOn, mnm::p_vibesOn, mnm::p_marimbaOn, mnm::p_gtrOn, mnm::p_bassOn, mnm::p_percOn };
const char* const kSoundIds[6] = { "sndKeys", "sndVibes", "sndMarimba", "sndGtr", "sndBass", "sndPerc" };
const char* const kNames[6] = { "E.PIANO", "VIBES", "MARIMBA", "GUITAR", "BASS", "PERC" };
} // namespace

MixView::MixView (MinamoProcessor& p) : processor (p)
{
    for (int i = 0; i < 6; ++i)
    {
        auto& box = sounds[(size_t) i];
        for (int k = 0; k < mnm::kNumSounds; ++k) box.addItem (mnm::kSoundNames[i][k], k + 1);
        box.setTitle (juce::String (kNames[i]) + " sound");
        box.setBounds ((int) column (i) + 2, 118, 86, 24);
        addAndMakeVisible (box);
        soundLinks[(size_t) i] = std::make_unique<juce::ComboBoxParameterAttachment> (*processor.state.getParameter (kSoundIds[i]), box);

        auto& s = volumes[(size_t) i];
        s.setSliderStyle (juce::Slider::RotaryVerticalDrag);
        s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        s.setAlpha (0.0f);      // 絵は自分で描く
        s.setTitle (juce::String (kNames[i]) + " volume");
        s.setBounds (knobRect (i).toNearestInt());
        addAndMakeVisible (s);
        volumeLinks[(size_t) i] = std::make_unique<juce::SliderParameterAttachment> (*processor.state.getParameter (mnm::kParams[kVolume[i]].id), s);
    }
    for (int i = 0; i < mnm::kNumForms; ++i) form.addItem (mnm::kForms[i].name, i + 1);
    form.setTitle ("Song form");
    form.setBounds (170, 376, 232, 26);
    addAndMakeVisible (form);
    formLink = std::make_unique<juce::ComboBoxParameterAttachment> (*processor.state.getParameter ("form"), form);

    nameBox.setBounds (602, 92, 240, 28);
    nameBox.setFont (ui::font (14));
    nameBox.setTextToShowWhenEmpty ("song name", colour::ink.withAlpha (0.45f));
    nameBox.setInputRestrictions (40);
    nameBox.setTitle ("Song name");
    nameBox.onReturnKey = [this] { save(); };
    nameBox.onTextChange = [this] { confirmSave.clear(); repaint(); };
    addAndMakeVisible (nameBox);
    list.setModel (this);
    list.setRowHeight (28);
    list.setBounds (602, 130, 328, 382);
    addAndMakeVisible (list);
    setSize (960, 640);
    reloadList();
}

void MixView::reloadList()
{
    names = processor.savedSongs();
    list.updateContent();
    list.repaint();
}

void MixView::refresh() { repaint(); }
void MixView::leave() { setLearning (false); confirmSave.clear(); confirmDelete.clear(); confirmCopy = false; status.clear(); }

void MixView::setLearning (bool on)
{
    learning = on;
    processor.setLearnTarget (-1);
    for (auto& s : volumes) s.setInterceptsMouseClicks (! on, false);
    repaint();
}

void MixView::paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected)
{
    if (row < 0 || row >= names.size()) return;
    if (selected) ui::gloss (g, { 2, 1, (float) w - 4, (float) h - 2 }, colour::onTop, colour::onLow, 6);
    ui::text (g, names[row], { 12, 0, (float) w - 20, (float) h }, 14);
}

void MixView::selectedRowsChanged (int row)
{
    confirmDelete.clear(); confirmSave.clear();
    if (row >= 0 && row < names.size()) nameBox.setText (names[row], false);
    repaint();
}

void MixView::listBoxItemDoubleClicked (int, const juce::MouseEvent&) { load(); }

void MixView::save()
{
    const auto file = processor.songFile (nameBox.getText());
    if (file == juce::File()) { say ("Type a name first"); return; }
    const auto name = file.getFileNameWithoutExtension();
    if (file.existsAsFile() && confirmSave != name) { confirmSave = name; say ("Same name exists. Press SAVE again."); return; }
    confirmSave.clear();
    const bool ok = processor.saveSong (name);
    reloadList();
    list.selectRow (names.indexOf (name));
    say (ok ? "Saved: " + name : juce::String ("Could not save"));
}

void MixView::load()
{
    const int row = list.getSelectedRow();
    if (row < 0 || row >= names.size()) { say ("Choose a song in the list"); return; }
    const auto name = names[row];
    say (processor.loadSong (name) ? "Loaded: " + name : juce::String ("Could not load"));
}

void MixView::remove()
{
    const int row = list.getSelectedRow();
    if (row < 0 || row >= names.size()) { say ("Choose a song in the list"); return; }
    const auto name = names[row];
    if (confirmDelete != name) { confirmDelete = name; say ("Press DELETE again to remove it"); return; }
    confirmDelete.clear();
    const bool ok = processor.deleteSong (name);
    list.deselectAllRows();
    reloadList();
    say (ok ? "Deleted: " + name : juce::String ("Could not delete"));
}

void MixView::paint (juce::Graphics& g)
{
    ui::glass (g, kMixer, 10); ui::glass (g, kForm, 10); ui::glass (g, kSongs, 10);

    // ── ミキサー ──
    ui::text (g, "MIXER  -  sound and volume", { 30, 67, 300, 20 }, 13);
    ui::button (g, kLearnBox, "MIDI LEARN", false, 11, 10);
    if (learning) { g.setColour (colour::learn); g.drawRoundedRectangle (kLearnBox, 10, 3); }
    const int keySound = juce::roundToInt (processor.value (mnm::p_keySound));
    for (int i = 0; i < 6; ++i)
    {
        ui::text (g, kNames[i], { column (i), 94, 90, 18 }, 12, juce::Justification::centred);
        const auto r = knobRect (i); const auto c = r.getCentre(); const float v = processor.value (kVolume[i]);
        const float angle = juce::MathConstants<float>::pi * (-0.75f + 1.5f * v);
        g.setColour (colour::lane[0].interpolatedWith (colour::orb[i], 0.8f)); g.fillEllipse (r);
        g.setColour (juce::Colour (0xffdff3ff)); g.fillEllipse (r.reduced (3));
        g.setColour (juce::Colour (0xffb4dcf4)); g.fillEllipse (r.reduced (7));
        g.setColour (colour::white); g.fillEllipse (r.getX() + 10, r.getY() + 5, r.getWidth() - 20, 20);
        const Rect dot (c.x + 15 * std::sin (angle) - 5, c.y - 15 * std::cos (angle) - 5, 10, 10);
        g.setColour (colour::glow); g.fillEllipse (dot);
        g.setColour (colour::dotDeep); g.drawEllipse (dot, 1.5f);
        ui::text (g, juce::String (juce::roundToInt (v * 100.0f)) + " %", { column (i), 208, 90, 18 }, 11, juce::Justification::centred);
        const bool on = processor.value (kAuto[i]) > 0.5f;
        ui::button (g, autoRect (i), on ? "AUTO ON" : "AUTO OFF", on, 11);
        if (i < 5) ui::button (g, keysRect (i), "KEYS", keySound == i, 11);
    }
    ui::text (g, "AUTO = plays by itself     KEYS = sound of the keyboard", { 30, 302, 530, 18 }, 11);

    // ── 構成 ──
    const int edit = processor.getEditPart(), playing = processor.playingPart;
    ui::text (g, "SONG FORM", { 30, 346, 200, 18 }, 13);
    ui::button (g, kPartA, "A", edit == 0, 18);
    ui::button (g, kPartB, "B", edit == 1, 18);
    ui::button (g, kCopy, confirmCopy ? "SURE? CLICK AGAIN" : (edit == 0 ? "COPY A TO B" : "COPY B TO A"), false, 11);
    std::array<int, 8> order {};
    const int n = mnm::formSections (juce::roundToInt (processor.value (mnm::p_form)), edit, order);
    for (int i = 0; i < n; ++i)
    {
        const Rect r (34.0f + 66.0f * (float) i, 418, 58, 40);
        const bool lit = playing == order[(size_t) i];
        ui::button (g, r, order[(size_t) i] == 0 ? "A" : "B", lit, 18, 10);
    }
    const auto parts = processor.getParts();
    for (int part = 0; part < mnm::kNumParts; ++part)
    {
        const auto& s = parts[(size_t) part];
        juce::String chords;
        for (int i = 0; i < s.count; ++i) chords << "  " << juce::String (s.blocks[(size_t) i].chord.name());
        g.setColour (colour::ink); g.setFont (ui::font (12));
        g.drawFittedText (juce::String (part == 0 ? "A:  " : "B:  ") + mnm::kTimeSigNames[s.timeSig] + "  " + juce::String (s.bars) + " bars  -" + chords,
                          34, 470 + 24 * part, 530, 20, juce::Justification::centredLeft, 1, 0.7f);
    }
    ui::text (g, "Click A or B, then choose chords and rhythm on PLAY / EDIT.", { 34, 540, 530, 18 }, 11);

    // ── 曲の保存 ──
    ui::text (g, "MY SONGS", { 602, 66, 200, 20 }, 13);
    ui::button (g, kSave, "SAVE", false, 12);
    ui::button (g, kLoad, "LOAD", true, 13);
    ui::button (g, kDeleteSong, "DELETE", false, 13);
    ui::text (g, status.isEmpty() ? juce::String ("Saves chords, rhythm, A/B and sounds.") : status, { 602, 554, 330, 18 }, 11);
}

void MixView::paintOverChildren (juce::Graphics& g)
{
    if (! learning) return;
    auto& map = processor.getMidiMap();
    auto tag = [&] (Rect r, int param)
    {
        const bool waiting = processor.getLearnTarget() == param;
        g.setColour (waiting ? colour::learn : colour::panelDark.withAlpha (0.92f));
        g.fillRoundedRectangle (r, 6);
        g.setColour (colour::white); g.setFont (ui::font (11));
        const int cc = map.ccFor (param);
        g.drawText (waiting ? juce::String ("WAIT...") : cc < 0 ? juce::String ("CC -") : "CC " + juce::String (cc), r, juce::Justification::centred, false);
    };
    for (int i = 0; i < 6; ++i)
    {
        tag (knobRect (i).withSizeKeepingCentre (62, 20), kVolume[i]);
        tag (autoRect (i).withSizeKeepingCentre (62, 18), kAuto[i]);
    }
}

bool MixView::hitTest (int x, int y)
{
    const juce::Point<float> p ((float) x, (float) y);
    return kMixer.contains (p) || kForm.contains (p) || kSongs.contains (p);
}

void MixView::mouseDown (const juce::MouseEvent& e)
{
    const auto p = e.position;
    if (! kCopy.contains (p)) confirmCopy = false;
    if (kLearnBox.contains (p)) { setLearning (! learning); return; }
    for (int i = 0; i < 6; ++i)
    {
        const bool onKnob = knobRect (i).contains (p), onAuto = autoRect (i).contains (p);
        if (learning && (onKnob || onAuto))
        {
            const int target = onKnob ? kVolume[i] : kAuto[i];
            if (e.mods.isPopupMenu()) { processor.getMidiMap().remove (target); processor.setLearnTarget (-1); }
            else processor.setLearnTarget (processor.getLearnTarget() == target ? -1 : target);
            repaint();
            return;
        }
        if (onAuto) { processor.setValue (kAuto[i], processor.value (kAuto[i]) > 0.5f ? 0.0f : 1.0f); repaint(); return; }
        if (i < 5 && keysRect (i).contains (p)) { processor.setValue (mnm::p_keySound, (float) i); repaint(); return; }
    }
    if (kPartA.contains (p)) { processor.setEditPart (0); repaint(); return; }
    if (kPartB.contains (p)) { processor.setEditPart (1); repaint(); return; }
    if (kCopy.contains (p))
    {
        if (confirmCopy) processor.copyPartToOther();
        confirmCopy = ! confirmCopy;
        repaint();
        return;
    }
    if (kSave.contains (p)) { save(); return; }
    if (kLoad.contains (p)) { load(); return; }
    if (kDeleteSong.contains (p)) { remove(); return; }
}
