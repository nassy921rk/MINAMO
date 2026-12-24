// 「この升目では何を鳴らすか」を決める。音を鳴らす部分と MIDI の書き出しが、同じものを使います。
#pragma once
#include "Song.h"
#include "../Params.h"

namespace mnm
{
// 音色の番号
enum Instrument { kEPiano = 0, kVibes, kMarimba, kGuitar, kBass, kNumInstruments };
inline constexpr const char* kInstrumentNames[kNumInstruments] = { "E.PIANO", "VIBES", "MARIMBA", "NYLON GTR", "BASS" };
inline constexpr int kDrum = 100;   // inst = kDrum + 0:rim 1:shaker 2:kick

struct Event { int inst; int note; float vel; float length; float delay; };  // length, delay は升目(16分音符)の数

inline float laneVelocity (int v) { return v == 3 ? 1.0f : v == 2 ? 0.75f : v == 1 ? 0.4f : 0.0f; }

template <typename Fn>
void eventsAt (const Song& song, const Params& p, int step, Fn&& emit)
{
    const int total = song.totalSteps();
    if (step < 0 || step >= total) return;

    if (p.percOn > 0.5f)
        for (int d = 0; d < 3; ++d)
            if (const float v = laneVelocity (song.lanes[(size_t) (laneRim + d)][(size_t) step]); v > 0)
                emit (Event { kDrum + d, 0, v, 0.5f, 0.0f });

    const int index = song.blockAt (step);
    if (index < 0) return;
    const auto& block = song.blocks[(size_t) index];
    const int end = block.start + block.length;
    std::array<int, kMaxNotes> notes {};
    const int n = block.chord.voicing (notes);
    if (n <= 0) return;

    const bool starts = step == block.start;
    // 小節の頭でない所から始まるコードは、升目が空でも頭で鳴らす(位置をずらしたのが聞こえるように)
    const bool pushed = starts && step % song.stepsPerBar() != 0;

    auto hit = [&] (int lane)
    {
        const float v = laneVelocity (song.lanes[(size_t) lane][(size_t) step]);
        return v > 0 ? v : (pushed ? 0.7f : 0.0f);
    };
    auto lengthTo = [&] (int lane)    // 次の音かコードの終わりまで
    {
        int len = 1;
        while (step + len < end && song.lanes[(size_t) lane][(size_t) (step + len)] == 0) ++len;
        return std::max (0.5f, static_cast<float> (len) - 0.3f);
    };

    if (p.keysOn > 0.5f)
        if (const float v = hit (laneKeys); v > 0)
            for (int i = 0; i < n; ++i) emit (Event { kEPiano, notes[(size_t) i], v * 0.7f, lengthTo (laneKeys), 0.0f });

    if (p.gtrOn > 0.5f)
        if (const float v = hit (laneGuitar); v > 0)
            for (int i = 0; i < n; ++i) emit (Event { kGuitar, notes[(size_t) i], v * 0.65f, lengthTo (laneGuitar), 0.09f * static_cast<float> (i) });

    if (const float v = hit (laneBass); v > 0)
    {
        const bool offBeat = (step % 8) >= 4 && ! starts;
        const int note = offBeat ? block.chord.bass + 7 : block.chord.bass;
        if (p.bassOn > 0.5f)      emit (Event { kBass, note, v * 0.8f, lengthTo (laneBass), 0.0f });
        else if (p.keysOn > 0.5f) emit (Event { kEPiano, note, v * 0.75f, lengthTo (laneBass), 0.0f });
    }

    if (p.vibesOn > 0.5f && (starts || step % song.stepsPerBar() == 0))
    {
        const float len = static_cast<float> (std::min (end - step, song.stepsPerBar())) * 0.9f;
        emit (Event { kVibes, notes[(size_t) (n - 1)] + 12, 0.55f, len, 0.0f });
        if (n > 2) emit (Event { kVibes, notes[(size_t) (n - 3)] + 12, 0.45f, len, 0.0f });
    }

    if (p.marimbaOn > 0.5f && step % 2 == 0)
    {
        static constexpr int order[8] = { 0, 2, 1, 3, 2, 3, 1, 2 };
        emit (Event { kMarimba, notes[(size_t) (order[(step / 2) % 8] % n)] + 12, step % 8 == 0 ? 0.6f : 0.4f, 1.6f, 0.0f });
    }
}
} // namespace mnm
