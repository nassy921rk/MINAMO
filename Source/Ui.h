// 画面の共通部品と色
#pragma once
#include "PluginProcessor.h"

// ───────── 色の一覧(色を変えたいときは、ここだけ直せば大丈夫です) ─────────
namespace colour
{
const juce::Colour ink        { 0xff042f4d };   // 濃い文字
const juce::Colour white      { 0xffffffff };
const juce::Colour glow       { 0xff5ae1ff };   // 選択中の光
const juce::Colour titleBlue  { 0xff012c55 };   // 題字のふち
const juce::Colour glassTop   { 0xd8ffffff };   // 半透明の窓
const juce::Colour glassLow   { 0xb0d4eeff };
const juce::Colour glassEdge  { 0xa60a325a };
const juce::Colour cardTop    { 0xffffffff };   // カードとボタン
const juce::Colour cardLow    { 0xffa9dbf8 };
const juce::Colour onTop      { 0xfff4ffd2 };   // 選択中・再生中
const juce::Colour onLow      { 0xff7ccc1c };
const juce::Colour dotOn      { 0xff10a6ea };
const juce::Colour dotDeep    { 0xff04477f };
const juce::Colour panelDark  { 0xff0a2c48 };   // テンポの表示窓
const juce::Colour panelText  { 0xffbdf6ff };
const juce::Colour learn      { 0xffff8a1f };   // MIDI LEARN の目印
const juce::Colour orb[6]     { juce::Colour (0xff0a8fd8), juce::Colour (0xff0fb59a), juce::Colour (0xfff59a08),
                                juce::Colour (0xffe4602f), juce::Colour (0xff6b5fe0), juce::Colour (0xff58b81a) };
// リズムの段の色: E.PIANO, NYLON GTR, BASS, RIM, SHAKER, KICK
const juce::Colour lane[6]    { juce::Colour (0xff10a6ea), juce::Colour (0xffe4602f), juce::Colour (0xff6b5fe0),
                                juce::Colour (0xff0a8fd8), juce::Colour (0xff58b81a), juce::Colour (0xff0fb59a) };
}

namespace ui
{
using Rect = juce::Rectangle<float>;

inline juce::Font font (float size) { return juce::Font (juce::FontOptions ("Segoe UI", size, juce::Font::bold)); }

inline void gloss (juce::Graphics& g, Rect r, juce::Colour top, juce::Colour bottom, float corner)
{
    juce::ColourGradient grad (top, r.getX(), r.getY(), bottom.brighter (0.5f), r.getX(), r.getBottom(), false);
    grad.addColour (0.48, top.interpolatedWith (bottom, 0.35f));
    grad.addColour (0.52, bottom);
    g.setGradientFill (grad);
    g.fillRoundedRectangle (r, corner);
}

inline void button (juce::Graphics& g, Rect r, const juce::String& text, bool lit = false, float size = 12.0f, float corner = 7.0f)
{
    gloss (g, r, lit ? colour::onTop : colour::cardTop, lit ? colour::onLow : colour::cardLow, corner);
    g.setColour (lit ? colour::onLow.darker (0.5f) : colour::dotOn.darker (0.2f));
    g.drawRoundedRectangle (r, corner, 1.0f);
    g.setColour (colour::ink); g.setFont (font (size));
    g.drawFittedText (text, r.toNearestInt().reduced (2, 0), juce::Justification::centred, 1, 0.6f);
}

inline void glass (juce::Graphics& g, Rect r, float corner)
{
    juce::DropShadow (juce::Colour (0x66001e46), 16, { 0, 6 }).drawForRectangle (g, r.toNearestInt());
    g.setGradientFill (juce::ColourGradient (colour::glassTop, r.getTopLeft(), colour::glassLow, r.getBottomRight(), false));
    g.fillRoundedRectangle (r, corner);
    g.setColour (colour::glassEdge); g.drawRoundedRectangle (r, corner, 1.0f);
    g.setColour (colour::white.withAlpha (0.9f)); g.drawRoundedRectangle (r.reduced (1.5f), corner - 1.0f, 1.0f);
}

inline void text (juce::Graphics& g, const juce::String& t, Rect r, float size, juce::Justification just = juce::Justification::centredLeft)
{
    g.setColour (colour::ink); g.setFont (font (size));
    g.drawText (t, r, just, false);
}

inline void outlined (juce::Graphics& g, const juce::String& t, Rect r, float size, juce::Colour fill, juce::Colour edge, juce::Justification just, float kerning = 0.0f)
{
    g.setFont (font (size).withExtraKerningFactor (kerning));
    g.setColour (edge.withAlpha (0.55f));
    for (int dx = -1; dx <= 1; ++dx)
        for (int dy = -1; dy <= 2; ++dy)
            g.drawText (t, r.translated ((float) dx, (float) dy), just, false);
    g.setColour (fill);
    g.drawText (t, r, just, false);
}

inline void fillKeyBox (juce::ComboBox& box)
{
    box.addItem ("Key: Original", 1);
    for (int i = 0; i < 12; ++i) box.addItem (juce::String ("Key: ") + mnm::kKeyNames[i], i + 2);
    box.setTitle ("Key");
}

// 「Original」のときは、いま何のキーかも出す
inline void showKey (juce::ComboBox& box, const mnm::Song& song)
{
    const juce::String text = "Key: Original (" + juce::String (mnm::kKeyNames[song.currentKey()]).upToFirstOccurrenceOf (" ", false, false) + ")";
    if (box.getItemText (0) == text) return;
    box.changeItemText (1, text);
    if (box.getSelectedId() == 1) { box.setSelectedId (0, juce::dontSendNotification); box.setSelectedId (1, juce::dontSendNotification); }
}

inline void fillArpBox (juce::ComboBox& box)
{
    juce::String category;
    for (int i = 0; i < mnm::kNumArps; ++i)
    {
        const auto& a = mnm::kArps[i];
        if (i > 0 && category != a.category) { category = a.category; box.addSectionHeading (category); }
        box.addItem (juce::String ("Arp: ") + a.name, i + 1);
    }
    box.setTitle ("Arpeggio");
}

inline void dragMidi (MinamoProcessor& p, juce::Component& source)
{
    const auto file = p.exportMidi (juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("MINAMO"));
    if (file.existsAsFile())
        juce::DragAndDropContainer::performExternalDragDropOfFiles ({ file.getFullPathName() }, false, &source);
}
} // namespace ui
