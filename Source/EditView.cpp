#include "EditView.h"

using ui::Rect;

namespace
{
// ── 配置 ──
constexpr float kLineX = 92, kLineW = 838, kChordY = 102, kChordH = 56, kLaneY = 166, kLaneGap = 26, kLaneH = 22;
const Rect kTimeline { 18, 58, 924, 270 }, kEdit { 18, 338, 560, 236 }, kIdeas { 588, 338, 354, 236 };
const Rect kPartA { 28, 63, 30, 20 }, kPartB { 62, 63, 30, 20 }, kCopy { 647, 63, 40, 20 };
const Rect kUndo { 740, 16, 62, 28 }, kAdd { 818, 63, 112, 20 }, kDelete { 470, 554, 92, 18 };

Rect rootRect (int i)    { return { 32.0f + 44.0f * (float) i, 368, 40, 24 }; }
Rect qualityRect (int i) { return { 32.0f + 76.0f * (float) (i % 7), 398.0f + 25.0f * (float) (i / 7), 74, 22 }; }
Rect ideaRect (int i)    { return { 602.0f + 166.0f * (float) (i % 2), 372.0f + 65.0f * (float) (i / 2), 158, 58 }; }
Rect stepperRect (int row, bool up) { return { up ? 540.0f : 470.0f, 474.0f + 20.0f * (float) row, 22, 18 }; }

constexpr int kKeyLow = 48, kWhiteKeys = 21;
constexpr float kKeyX = 32, kKeyY = 494, kKeyW = 16, kKeyH = 70;
const int kWhiteSemis[7] = { 0, 2, 4, 5, 7, 9, 11 };
const int kBlackSemis[7] = { 1, 3, -1, 6, 8, 10, -1 };

Rect whiteKey (int i) { return { kKeyX + kKeyW * (float) i, kKeyY, kKeyW - 1, kKeyH }; }
Rect blackKey (int i) { return { kKeyX + kKeyW * (float) i + kKeyW - 5, kKeyY, 10, 42 }; }

int keyNoteAt (juce::Point<float> p)
{
    for (int i = 0; i < kWhiteKeys; ++i)
        if (kBlackSemis[i % 7] >= 0 && blackKey (i).contains (p)) return kKeyLow + 12 * (i / 7) + kBlackSemis[i % 7];
    for (int i = 0; i < kWhiteKeys; ++i)
        if (whiteKey (i).contains (p)) return kKeyLow + 12 * (i / 7) + kWhiteSemis[i % 7];
    return -1;
}

const int kLaneParam[mnm::kNumLanes] = { mnm::p_keysOn, mnm::p_gtrOn, mnm::p_bassOn, mnm::p_percOn, mnm::p_percOn, mnm::p_percOn };
} // namespace

EditView::EditView (MinamoProcessor& p) : processor (p), song (p.getSong()), lastSeen (song)
{
    for (int i = 0; i < mnm::kNumTimeSigs; ++i) sig.addItem (mnm::kTimeSigNames[i], i + 1);
    for (int n : { 1, 2, 4, 8 }) bars.addItem (juce::String (n) + (n == 1 ? " BAR" : " BARS"), n);
    snapBox.addItem ("SNAP 1/16", 1); snapBox.addItem ("SNAP 1/8", 2); snapBox.addItem ("SNAP 1/4", 4);
    snapBox.setSelectedId (2, juce::dontSendNotification);
    int id = 1;
    for (const auto& r : mnm::kRhythms) rhythm.addItem (r.name, id++);

    ui::fillKeyBox (keyBox);
    keyBox.setBounds (300, 63, 160, 20);
    addAndMakeVisible (keyBox);
    keyLink = std::make_unique<juce::ComboBoxParameterAttachment> (*processor.state.getParameter ("key"), keyBox);
    ui::fillArpBox (arpBox);
    arpBox.setBounds (98, 63, 194, 20);
    addAndMakeVisible (arpBox);
    arpLink = std::make_unique<juce::ComboBoxParameterAttachment> (*processor.state.getParameter ("arp"), arpBox);
    sig.setBounds (574, 16, 70, 28); bars.setBounds (650, 16, 82, 28);
    rhythm.setBounds (470, 63, 170, 20); snapBox.setBounds (692, 63, 118, 20);
    for (auto* c : { &sig, &bars, &rhythm, &snapBox }) addAndMakeVisible (*c);
    rhythmLink = std::make_unique<juce::ComboBoxParameterAttachment> (*processor.state.getParameter ("rhythm"), rhythm);

    sig.onChange  = [this] { const int v = sig.getSelectedId() - 1; if (v >= 0 && v != song.timeSig) edit ([v] (mnm::Song& s) { s.setTimeSig (v); }); };
    bars.onChange = [this] { const int v = bars.getSelectedId(); if (v > 0 && v != song.bars) edit ([v] (mnm::Song& s) { s.setBars (v); }); };
    setWantsKeyboardFocus (true);
    setSize (960, 640);
    refresh();
}

void EditView::pushUndo (const mnm::Song& s)
{
    history.push_back (s);
    if (history.size() > 100) history.erase (history.begin());
}

void EditView::edit (const std::function<void (mnm::Song&)>& change, bool audition)
{
    song = processor.getSong();
    pushUndo (song);
    change (song);
    processor.setSong (song);
    lastSeen = song;
    seenVersion = 0;
    refresh();
    if (audition && ! processor.hostPlaying && processor.value (mnm::p_play) < 0.5f) processor.playChordFromUi (selected);
}

void EditView::undo()
{
    if (history.empty()) return;
    song = history.back(); history.pop_back();
    processor.setSong (song);
    lastSeen = song;
    seenVersion = 0;
    refresh();
}

void EditView::refresh()
{
    const int part = processor.getEditPart(), loads = processor.loadCount;
    const bool switched = part != seenPart || loads != seenLoad;   // A/B の切り替えや、曲の読み込み
    const auto latest = processor.getSong();
    if (switched || seenVersion != processor.getSongVersion() || latest.progression != song.progression || latest.keyChoice != song.keyChoice || latest.rhythm != song.rhythm)
    {
        song = latest;
        // 一覧から別の進行・リズムを選んだときも、元に戻せるようにする
        if (switched) { history.clear(); selected = 0; confirmCopy = false; }
        else if (song.progression != lastSeen.progression || song.rhythm != lastSeen.rhythm || song.keyChoice != lastSeen.keyChoice) pushUndo (lastSeen);
        seenPart = part; seenLoad = loads;
        lastSeen = song;
        ui::showKey (keyBox, song);
        seenVersion = processor.getSongVersion();
        selected = juce::jlimit (0, juce::jmax (0, song.count - 1), selected);
        ideas = mnm::ideasFor (song, selected);
        // 表示している値と違うときだけ書き換える(選んだ項目が戻らないように)
        if (sig.getSelectedId() != song.timeSig + 1) sig.setSelectedId (song.timeSig + 1, juce::dontSendNotification);
        if (bars.getSelectedId() != song.bars)       bars.setSelectedId (song.bars, juce::dontSendNotification);
    }
    repaint();
}

int EditView::snap() const        { return juce::jmax (1, snapBox.getSelectedId()); }
float EditView::stepWidth() const { return kLineW / (float) song.totalSteps(); }
int EditView::stepAt (float x) const { return juce::jlimit (0, song.totalSteps() - 1, (int) std::floor ((x - kLineX) / stepWidth())); }

Rect EditView::blockRect (int i) const
{
    const auto& b = song.blocks[(size_t) i];
    return { kLineX + stepWidth() * (float) b.start + 1.0f, kChordY, juce::jmax (4.0f, stepWidth() * (float) b.length - 2.0f), kChordH };
}

void EditView::paint (juce::Graphics& g)
{
    const int step = processor.shownStep;
    ui::button (g, kUndo, "UNDO", false, 12);
    ui::glass (g, kTimeline, 10); ui::glass (g, kEdit, 10); ui::glass (g, kIdeas, 10);

    // ── タイムライン ──
    const int part = processor.getEditPart();
    ui::button (g, kPartA, "A", part == 0, 13);
    ui::button (g, kPartB, "B", part == 1, 13);
    ui::button (g, kCopy, confirmCopy ? "OK?" : (part == 0 ? "A>B" : "B>A"), confirmCopy, 11);
    ui::button (g, kAdd, "+ ADD CHORD", false, 11);
    const int perBar = song.stepsPerBar();
    const float sw = stepWidth();
    for (int s = 0; s <= song.totalSteps(); s += (song.timeSig == 2 ? 6 : 4))
    {
        const bool barLine = s % perBar == 0;
        g.setColour (juce::Colour (0xff2c6f9e).withAlpha (barLine ? 0.7f : 0.22f));
        g.fillRect (Rect (kLineX + sw * (float) s - (barLine ? 1.0f : 0.5f), barLine ? 86.0f : 100.0f, barLine ? 2.0f : 1.0f, barLine ? 236.0f : 222.0f));
    }
    for (int bar = 0; bar < song.bars; ++bar)
        ui::text (g, "BAR " + juce::String (bar + 1), { kLineX + sw * (float) (bar * perBar) + 5, 86, 60, 14 }, 10);
    ui::text (g, "CHORD", { 30, kChordY + 18, 60, 20 }, 12);

    const int playingBlock = step >= 0 ? song.blockAt (step) : -1;
    for (int i = 0; i < song.count; ++i)
    {
        const auto r = blockRect (i);
        const bool sel = i == selected;
        if (sel) { g.setColour (colour::glow.withAlpha (0.7f)); g.fillRoundedRectangle (r.expanded (3), 9); }
        ui::button (g, r, juce::String (song.blocks[(size_t) i].chord.name()), sel || i == playingBlock, 16);
    }

    for (int lane = 0; lane < mnm::kNumLanes; ++lane)
    {
        const float y = kLaneY + kLaneGap * (float) lane;
        const bool on = processor.value (kLaneParam[lane]) > 0.5f;
        g.setColour (colour::lane[lane].withAlpha (on ? 1.0f : 0.3f)); g.fillEllipse (28, y + 7, 8, 8);
        g.setColour (colour::ink.withAlpha (on ? 1.0f : 0.4f)); g.setFont (ui::font (10));
        g.drawText (mnm::kLaneNames[lane], Rect (39, y, 52, kLaneH), juce::Justification::centredLeft, false);
        if (lane == mnm::laneKeys && arpOn())
        {
            drawArp (g, y, on);
            continue;
        }
        for (int s = 0; s < song.totalSteps(); ++s)
        {
            const int v = song.lanes[(size_t) lane][(size_t) s];
            const Rect cell (kLineX + sw * (float) s + 0.8f, y, sw - 1.6f, kLaneH);
            g.setColour (v == 0 ? colour::white.withAlpha (0.75f)
                                : colour::lane[lane].withMultipliedAlpha (on ? (v == 1 ? 0.45f : v == 2 ? 0.82f : 1.0f) : 0.25f));
            g.fillRoundedRectangle (cell, juce::jmin (5.0f, sw * 0.4f));
            if (v == 3) { g.setColour (colour::white); g.fillRect (cell.withHeight (3).reduced (1.5f, 0).translated (0, 3)); }
        }
    }
    if (step >= 0)
    {
        g.setColour (colour::onLow); g.fillRect (Rect (kLineX + sw * (float) step, 98, 3, 224));
    }

    // ── コードの編集 ──
    if (selected >= song.count)
    {
        ui::text (g, "Double-click the timeline to add a chord.", { 40, 440, 400, 20 }, 14);
        return;
    }
    const auto& chord = song.blocks[(size_t) selected].chord;
    ui::text (g, "CHORD EDIT - " + juce::String (chord.name()), { 32, 345, 400, 18 }, 14);
    for (int i = 0; i < 12; ++i) ui::button (g, rootRect (i), mnm::kPitchNames[i], i == chord.root);
    for (int i = 0; i < mnm::kNumQualities; ++i)
    {
        const juce::String label (mnm::kQualities[i].suffix);
        ui::button (g, qualityRect (i), label.isEmpty() ? "maj" : label, i == chord.quality && ! chord.custom, 11);
    }
    ui::text (g, "NOTES - click a key to add or remove", { 32, 476, 320, 14 }, 10);
    std::array<int, mnm::kMaxNotes> notes {};
    const int n = chord.voicing (notes);
    auto used = [&] (int note) { return std::find (notes.begin(), notes.begin() + n, note) != notes.begin() + n; };
    for (int i = 0; i < kWhiteKeys; ++i)
    {
        g.setColour (used (kKeyLow + 12 * (i / 7) + kWhiteSemis[i % 7]) ? colour::onLow : colour::white);
        g.fillRoundedRectangle (whiteKey (i), 3);
        g.setColour (juce::Colour (0xff2c6f9e)); g.drawRoundedRectangle (whiteKey (i), 3, 1);
    }
    for (int i = 0; i < kWhiteKeys; ++i)
    {
        if (kBlackSemis[i % 7] < 0) continue;
        g.setColour (used (kKeyLow + 12 * (i / 7) + kBlackSemis[i % 7]) ? colour::onLow.darker (0.3f) : juce::Colour (0xff06304f));
        g.fillRoundedRectangle (blackKey (i), 2);
    }
    const char* titles[4] = { "OCTAVE", "INVERSION", "SPREAD", "BASS NOTE" };
    const char* spreads[3] = { "close", "open", "wide" };
    const juce::String values[4] = { juce::String (chord.octave), juce::String (chord.inversion), spreads[chord.spread], mnm::kPitchNames[mnm::pc (chord.bass)] };
    for (int row = 0; row < 4; ++row)
    {
        ui::text (g, titles[row], { 384, 474.0f + 20.0f * (float) row, 84, 18 }, 10);
        ui::button (g, stepperRect (row, false), "<");
        ui::button (g, { 494, 474.0f + 20.0f * (float) row, 44, 18 }, values[row], false, 11);
        ui::button (g, stepperRect (row, true), ">");
    }
    ui::button (g, kDelete, "DELETE", false, 11);

    // ── 提案 ──
    ui::text (g, "OSHARE IDEAS - click to try, UNDO to go back", { 602, 345, 330, 18 }, 13);
    for (size_t i = 0; i < ideas.size(); ++i)
    {
        const auto r = ideaRect ((int) i);
        ui::button (g, r, {}, false, 12, 28);
        g.setColour (colour::ink); g.setFont (ui::font (17));
        g.drawFittedText (juce::String (ideas[i].label), r.withHeight (34).translated (0, 4).toNearestInt().reduced (8, 0), juce::Justification::centred, 1, 0.6f);
        ui::text (g, juce::String (ideas[i].why), r.withTrimmedTop (34).withHeight (16), 10, juce::Justification::centred);
    }
}

bool EditView::arpOn() const { return processor.value (mnm::p_arp) > 0.5f; }

// アルペジオが ON のときの E.PIANO の段: 鳴る音を、高さ順の点で表示する
void EditView::drawArp (juce::Graphics& g, float y, bool on)
{
    g.setColour (colour::white.withAlpha (0.75f));
    g.fillRoundedRectangle ({ kLineX + 0.8f, y, kLineW - 1.6f, kLaneH }, 5);
    mnm::Params p;
    for (int i = 0; i < mnm::kNumParams; ++i) p.*(mnm::kParams[i].field) = processor.value (i);
    p.keysOn = p.bassOn = 1; p.percOn = p.gtrOn = p.vibesOn = p.marimbaOn = 0;
    const float sw = stepWidth();
    g.setColour (colour::lane[mnm::laneKeys].withMultipliedAlpha (on ? 1.0f : 0.25f));
    for (int s = 0; s < song.totalSteps(); ++s)
        mnm::eventsAt (song, p, s, [&] (const mnm::Event& e)
        {
            if (e.inst != mnm::kEPiano) return;
            const float x = kLineX + sw * ((float) s + e.delay);
            const float h = juce::jlimit (0.0f, 1.0f, (float) (e.note - 52) / 48.0f);
            g.fillRoundedRectangle (x + 0.5f, y + (kLaneH - 4.0f) * (1.0f - h), juce::jmax (2.0f, sw * juce::jmin (e.length, 1.0f) - 1.0f), 4.0f, 2.0f);
        });
}

bool EditView::hitTest (int x, int y)
{
    const juce::Point<float> p ((float) x, (float) y);
    if (kUndo.contains (p) || kTimeline.contains (p) || kEdit.contains (p) || kIdeas.contains (p)) return true;
    return sig.getBounds().contains (x, y) || bars.getBounds().contains (x, y);
}

void EditView::deleteSelected()
{
    if (selected < song.count) edit ([this] (mnm::Song& s) { s.removeBlock (selected); });
}

bool EditView::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress::deleteKey || k == juce::KeyPress::backspaceKey) { deleteSelected(); return true; }
    if (k == juce::KeyPress ('z', juce::ModifierKeys::commandModifier, 0)) { undo(); return true; }
    return false;
}

void EditView::mouseDown (const juce::MouseEvent& e)
{
    const auto p = e.position;
    drag = Drag::none;
    song = processor.getSong();
    if (! kCopy.contains (p)) confirmCopy = false;
    if (kPartA.contains (p) || kPartB.contains (p)) { processor.setEditPart (kPartA.contains (p) ? 0 : 1); refresh(); return; }
    if (kCopy.contains (p))
    {
        if (confirmCopy) processor.copyPartToOther();   // 2回押して実行
        confirmCopy = ! confirmCopy;
        repaint();
        return;
    }
    if (kUndo.contains (p)) { undo(); return; }
    if (kAdd.contains (p)) { edit ([this] (mnm::Song& s) { selected = juce::jmax (0, s.addBlock (selected)); }); return; }

    // コードの帯: 端をつかむと伸び縮み、真ん中は移動
    for (int i = 0; i < song.count; ++i)
    {
        const auto r = blockRect (i);
        if (! r.contains (p)) continue;
        selected = i;
        ideas = mnm::ideasFor (song, selected);
        if (e.mods.isPopupMenu()) { deleteSelected(); return; }
        const float grip = juce::jmin (9.0f, r.getWidth() * 0.25f);
        drag = p.x < r.getX() + grip ? Drag::stretchLeft : p.x > r.getRight() - grip ? Drag::stretchRight : Drag::move;
        dragBlock = i; atDragStart = song; grabStep = stepAt (p.x);
        if (! processor.hostPlaying && processor.value (mnm::p_play) < 0.5f) processor.playChordFromUi (i);
        repaint();
        return;
    }

    // リズムの升目: 左クリックで ON/OFF(Shift は強さを切り替え)、右クリックで消す
    for (int lane = 0; lane < mnm::kNumLanes; ++lane)
    {
        const float y = kLaneY + kLaneGap * (float) lane;
        if (p.y < y || p.y >= y + kLaneH) continue;
        if (p.x < kLineX) { processor.setValue (kLaneParam[lane], processor.value (kLaneParam[lane]) > 0.5f ? 0.0f : 1.0f); return; }
        if (p.x >= kLineX + kLineW) return;
        if (lane == mnm::laneKeys && arpOn()) return;   // アルペジオ中は、この段は使わない
        const int s = stepAt (p.x);
        const int now = song.lanes[(size_t) lane][(size_t) s];
        paintLane = lane;
        paintValue = e.mods.isPopupMenu() ? 0 : e.mods.isShiftDown() ? (now % 3) + 1 : (now == 0 ? 2 : 0);
        pushUndo (song);
        song.lanes[(size_t) lane][(size_t) s] = (std::uint8_t) paintValue;
        processor.setSong (song); lastSeen = song;
        drag = Drag::paint;
        repaint();
        return;
    }

    if (selected >= song.count) return;
    for (int i = 0; i < 12; ++i)
        if (rootRect (i).contains (p))
        {
            edit ([this, i] (mnm::Song& s) { auto& c = s.blocks[(size_t) selected].chord; c.build (i, c.quality); }, true);
            return;
        }
    for (int i = 0; i < mnm::kNumQualities; ++i)
        if (qualityRect (i).contains (p))
        {
            edit ([this, i] (mnm::Song& s) { auto& c = s.blocks[(size_t) selected].chord; c.build (c.root, i); }, true);
            return;
        }
    if (const int note = keyNoteAt (p); note >= 0)
    {
        edit ([this, note] (mnm::Song& s) { s.blocks[(size_t) selected].chord.toggleNote (note); }, true);
        return;
    }
    for (int row = 0; row < 4; ++row)
        for (bool up : { false, true })
            if (stepperRect (row, up).contains (p))
            {
                const int d = up ? 1 : -1;
                edit ([this, row, d] (mnm::Song& s)
                {
                    auto& c = s.blocks[(size_t) selected].chord;
                    if (row == 0)      c.octave = juce::jlimit (-2, 2, c.octave + d);
                    else if (row == 1) c.inversion = juce::jlimit (-3, 3, c.inversion + d);
                    else if (row == 2) c.spread = juce::jlimit (0, 2, c.spread + d);
                    else               c.bass = 36 + mnm::pc (c.bass + d);
                }, true);
                return;
            }
    if (kDelete.contains (p)) { deleteSelected(); return; }
    for (size_t i = 0; i < ideas.size(); ++i)
        if (ideaRect ((int) i).contains (p))
        {
            const auto idea = ideas[i];
            edit ([this, idea] (mnm::Song& s) { mnm::applyIdea (s, selected, idea); }, true);
            return;
        }
}

void EditView::mouseDrag (const juce::MouseEvent& e)
{
    if (drag == Drag::none) return;
    if (drag == Drag::paint)
    {
        if (e.position.x < kLineX || e.position.x >= kLineX + kLineW) return;
        const int s = stepAt (e.position.x);
        if (song.lanes[(size_t) paintLane][(size_t) s] == paintValue) return;
        song.lanes[(size_t) paintLane][(size_t) s] = (std::uint8_t) paintValue;
        processor.setSong (song); lastSeen = song;
        repaint();
        return;
    }

    const int grid = snap();
    const float exact = (e.position.x - kLineX) / stepWidth();
    const auto original = atDragStart.blocks[(size_t) dragBlock];
    mnm::Block b = original;
    const int delta = juce::roundToInt ((exact - ((float) grabStep + 0.5f)) / (float) grid) * grid;
    const int edge = juce::roundToInt (exact / (float) grid) * grid;
    const int end = original.start + original.length;

    if (drag == Drag::move)             b.start = juce::jlimit (0, atDragStart.totalSteps() - b.length, original.start + delta);
    else if (drag == Drag::stretchLeft) { b.start = juce::jlimit (0, end - 1, edge); b.length = end - b.start; }
    else                                b.length = juce::jlimit (1, atDragStart.totalSteps() - b.start, edge - b.start);

    mnm::Song changed = atDragStart;
    changed.removeBlock (dragBlock);
    selected = juce::jmax (0, changed.place (b));
    song = changed;
    processor.setSong (song); lastSeen = song;
    ideas = mnm::ideasFor (song, selected);
    repaint();
}

void EditView::mouseUp (const juce::MouseEvent&)
{
    if ((drag == Drag::move || drag == Drag::stretchLeft || drag == Drag::stretchRight) && song.toText() != atDragStart.toText())
        pushUndo (atDragStart);
    drag = Drag::none;
    seenVersion = 0;
}

void EditView::mouseDoubleClick (const juce::MouseEvent& e)
{
    const auto p = e.position;
    if (p.y < kChordY || p.y > kChordY + kChordH || p.x < kLineX || p.x >= kLineX + kLineW) return;
    const int s = stepAt (p.x);
    if (song.blockAt (s) >= 0) return;
    edit ([this, s] (mnm::Song& song_)
    {
        mnm::Block b;
        b.start = (s / snap()) * snap();
        b.length = 1;
        while (b.start + b.length < song_.totalSteps() && b.length < song_.stepsPerBar() && song_.blockAt (b.start + b.length) < 0) ++b.length;
        if (song_.count > 0) b.chord = song_.blocks[(size_t) juce::jlimit (0, song_.count - 1, selected)].chord; else b.chord.build (0, 0);
        selected = juce::jmax (0, song_.place (b));
    }, true);
}
