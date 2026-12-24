// MIDI LEARN の割り当て表
//   CC(ノブやフェーダー) → 画面のつまみ・ボタン
//   ノート(パッド・鍵盤)  → コードのカード(4枚)と PLAY
// 保存先(Windows): %APPDATA%\BedroomLab\MINAMO\midi-map.xml
#pragma once
#include <array>
#include <atomic>
#include <juce_events/juce_events.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_data_structures/juce_data_structures.h>
#include "Params.h"

// 覚える対象の番号: 0〜 はつまみ、kLearnAction + n はノートで動かす操作(コードと PLAY)
inline constexpr int kLearnAction = 1000;
inline constexpr int kNumActions = 9;   // 0〜3=コード1〜4、4=PLAY、5〜8=コード5〜8
inline int chordOfAction (int a) { return a < 0 || a == 4 ? -1 : (a < 4 ? a : a - 1); }
inline int actionOfChord (int c) { return c < 4 ? c : c + 1; }

class MidiMap final : private juce::AsyncUpdater
{
public:
    MidiMap() { clearTables(); load(); }
    ~MidiMap() override { cancelPendingUpdate(); saveIfChanged(); }

    static bool canAssign (int cc) { return cc >= 0 && cc < 120 && cc != 64; }

    int paramFor (int cc) const  { return cc >= 0 && cc < 128 ? ccToParam[(size_t) cc].load() : -1; }
    int ccFor (int param) const  { for (int i = 0; i < 128; ++i) if (ccToParam[(size_t) i] == param) return i; return -1; }
    int actionFor (int note) const { return note >= 0 && note < 128 ? noteToAction[(size_t) note].load() : -1; }
    int noteFor (int action) const { for (int i = 0; i < 128; ++i) if (noteToAction[(size_t) i] == action) return i; return -1; }

    void assign (int cc, int param)
    {
        if (! canAssign (cc) || param < 0 || param >= mnm::kNumParams) return;
        erase (ccToParam, param);
        ccToParam[(size_t) cc] = param;
        changed();
    }

    void assignNote (int note, int action)
    {
        if (note < 0 || note > 127 || action < 0 || action >= kNumActions) return;
        erase (noteToAction, action);
        noteToAction[(size_t) note] = action;
        changed();
    }

    void remove (int target)
    {
        if (target >= kLearnAction) erase (noteToAction, target - kLearnAction);
        else                        erase (ccToParam, target);
        changed();
    }

    void clear() { clearTables(); changed(); }
    int getVersion() const { return version.load(); }

private:
    using Table = std::array<std::atomic<int>, 128>;

    static void erase (Table& t, int value)
    {
        for (auto& slot : t) { int expected = value; slot.compare_exchange_strong (expected, -1); }
    }

    void clearTables() { for (auto& s : ccToParam) s = -1; for (auto& s : noteToAction) s = -1; }

    static juce::File getFile()
    {
        return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                 .getChildFile ("BedroomLab").getChildFile ("MINAMO").getChildFile ("midi-map.xml");
    }

    void changed() { ++version; unsaved = true; triggerAsyncUpdate(); }  // 保存は音の処理の外で
    void handleAsyncUpdate() override { saveIfChanged(); }

    void saveIfChanged()
    {
        if (! unsaved.exchange (false)) return;
        juce::XmlElement xml ("MINAMO_MIDI_MAP");
        for (int i = 0; i < 128; ++i)
        {
            if (const int p = ccToParam[(size_t) i]; p >= 0)
            {
                auto* e = xml.createNewChildElement ("MAP");
                e->setAttribute ("cc", i);
                e->setAttribute ("param", mnm::kParams[p].id);
            }
            if (const int a = noteToAction[(size_t) i]; a >= 0)
            {
                auto* e = xml.createNewChildElement ("PAD");
                e->setAttribute ("note", i);
                e->setAttribute ("action", a);
            }
        }
        const auto file = getFile();
        if (file.getParentDirectory().createDirectory().wasOk()) xml.writeTo (file);
    }

    void load()
    {
        const auto xml = juce::parseXML (getFile());
        if (xml == nullptr || ! xml->hasTagName ("MINAMO_MIDI_MAP")) return;
        for (auto* e : xml->getChildIterator())
        {
            if (e->hasTagName ("MAP"))
            {
                const int cc = e->getIntAttribute ("cc", -1);
                for (int i = 0; i < mnm::kNumParams; ++i)
                    if (e->getStringAttribute ("param") == mnm::kParams[i].id && canAssign (cc)) ccToParam[(size_t) cc] = i;
            }
            else if (e->hasTagName ("PAD"))
            {
                const int note = e->getIntAttribute ("note", -1), action = e->getIntAttribute ("action", -1);
                if (note >= 0 && note < 128 && action >= 0 && action < kNumActions) noteToAction[(size_t) note] = action;
            }
        }
    }

    Table ccToParam, noteToAction;
    std::atomic<int> version { 0 };
    std::atomic<bool> unsaved { false };
};
