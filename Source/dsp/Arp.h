// エレピのアルペジオ。型の一覧と、「何番目のきざみで何の音を鳴らすか」を決めます。
#pragma once
#include <algorithm>
#include <array>
#include <cstring>
#include "Song.h"

namespace mnm
{
// algo: 0=なし  1〜8=音の数に合わせて自動で並べる  100=文字で書いた型
// 文字の型: 空白区切りが1きざみ。数字=下から何番目の音(同時に複数も可)  .=休み  -=前の音をのばす
struct ArpPattern { const char* category; const char* name; int algo; const char* steps; };

inline constexpr ArpPattern kArps[] =
{
    { "OFF",    "Off",              0, "" },
    { "BASIC",  "Up",               1, "" },
    { "BASIC",  "Down",             2, "" },
    { "BASIC",  "Up Down",          3, "" },
    { "BASIC",  "Down Up",          4, "" },
    { "BASIC",  "Outside In",       5, "" },
    { "BASIC",  "Inside Out",       6, "" },
    { "BASIC",  "Low Pedal",        7, "" },
    { "BASIC",  "High Pedal",       8, "" },

    { "FLOW",   "Alberti",        100, "1 4 3 4 2 4 3 4" },
    { "FLOW",   "Broken Thirds",  100, "1 3 2 4 3 5 4 6" },
    { "FLOW",   "Rolling Six",    100, "1 2 3 4 3 2" },
    { "FLOW",   "Waterfall",      100, "8 7 6 5 7 6 5 4" },
    { "FLOW",   "Wave",           100, "1 2 3 5 4 3 2 3" },
    { "FLOW",   "Zigzag",         100, "1 3 2 4 1 4 2 3" },
    { "FLOW",   "Climb",          100, "1 2 3 2 3 4 3 4 5 4 5 6" },

    { "LOUNGE", "Bossa Pluck",    100, "1 . 34 2 . 34 . 2" },
    { "LOUNGE", "Bossa Sway",     100, "1 3 . 24 1 . 34 ." },
    { "LOUNGE", "Cafe Comp",      100, ". 234 . . 1 . 234 ." },
    { "LOUNGE", "Lazy Roll",      100, "1 2 3 4 - - . ." },
    { "LOUNGE", "Sunset Drive",   100, "1 . 3 4 . 2 3 ." },
    { "LOUNGE", "Question Reply", 100, "1 2 4 - 3 2 1 -" },

    { "MENU",   "Bubbles",        100, "1 5 . 3 7 . 4 ." },
    { "MENU",   "Twinkle",        100, "5 8 6 7 . 5 8 ." },
    { "MENU",   "Droplets",       100, "7 . . 5 . . 6 ." },
    { "MENU",   "Skip",           100, "1 . 3 . 2 4 . 5" },
    { "MENU",   "Ping Pong",      100, "1 8 2 7 3 6 4 5" },
    { "MENU",   "Sparkle Run",    100, "1 2 3 4 5 6 7 8 . . . ." },
    { "MENU",   "Loading",        100, "1 2 3 . 2 3 4 . 3 4 5 . 4 5 6 ." },

    { "WALTZ",  "Waltz Lilt",     100, "1 34 34" },
    { "WALTZ",  "Waltz Flow",     100, "1 2 3 4 3 2" },
    { "WALTZ",  "Music Box",      100, "1 5 3 7 4 6" },

    { "DREAMY", "Harp",           100, "1 2 3 4 5 6 7 - - - - - - - - -" },
    { "DREAMY", "Slow Bloom",     100, "1 - 2 - 3 - 4 - 6 - - - - - - -" },
    { "DREAMY", "Echo",           100, "4 4 . 3 3 . 2 2 . 1 1 ." },
    { "DREAMY", "Floating",       100, "13 - 4 - 2 - 5 -" },
    { "DREAMY", "Heartbeat",      100, "12 34 . . 12 34 . ." },
    { "DREAMY", "Gallop",         100, "1 . 2 3 . 4 5 . 4 3 . 2" },
};
inline constexpr int kNumArps = static_cast<int> (sizeof (kArps) / sizeof (kArps[0]));

inline constexpr int kNumArpRates = 6, kNumArpRanges = 3;
inline constexpr const char* kArpRateNames[kNumArpRates] = { "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32" };
inline constexpr float kArpRateSteps[kNumArpRates] = { 4.0f, 2.0f, 4.0f / 3.0f, 1.0f, 2.0f / 3.0f, 0.5f };  // 16分音符いくつ分
inline constexpr const char* kArpRangeNames[kNumArpRanges] = { "1 OCT", "2 OCT", "3 OCT" };

struct ArpTick { int count = 0; int ties = 0; std::array<int, kMaxNotes> note {}; };

// voicing は低い順の n 音。tick はコードの頭から数えたきざみの番号
inline ArpTick arpTick (int pattern, int range, const std::array<int, kMaxNotes>& voicing, int n, int tick)
{
    ArpTick out;
    if (pattern <= 0 || pattern >= kNumArps || n <= 0 || tick < 0) return out;
    range = std::clamp (range, 1, kNumArpRanges);
    const auto& a = kArps[pattern];
    auto noteAt = [&] (int i) { return voicing[(size_t) (i % n)] + 12 * (i / n); };

    if (a.algo != 100)
    {
        const int m = n * range;
        const int loop = std::max (1, 2 * m - 2);
        const int up = tick % m;
        const int upDown = tick % loop < m ? tick % loop : loop - tick % loop;
        int i = up;
        if (a.algo == 2)      i = m - 1 - up;
        else if (a.algo == 3) i = upDown;
        else if (a.algo == 4) i = m - 1 - upDown;
        else if (a.algo == 5) i = up % 2 == 0 ? up / 2 : m - 1 - up / 2;                      // 外から内
        else if (a.algo == 6) { const int k = m - 1 - up; i = k % 2 == 0 ? k / 2 : m - 1 - k / 2; }
        else if (a.algo == 7) i = tick % 2 == 0 ? 0 : 1 + (tick / 2) % std::max (1, m - 1);   // 低い音をはさむ
        else if (a.algo == 8) i = tick % 2 == 1 ? m - 1 : (tick / 2) % std::max (1, m - 1);   // 高い音をはさむ
        out.note[0] = noteAt (std::min (i, m - 1)); out.count = 1;
        return out;
    }

    int length = 1;
    for (const char* p = a.steps; *p; ++p) if (*p == ' ') ++length;
    const int octave = 12 * ((tick / length) % range);      // 音域が広いと、1周ごとに1オクターブ上がる
    const char* p = a.steps;
    for (int skip = tick % length; skip > 0; --skip) p = std::strchr (p, ' ') + 1;
    for (; *p && *p != ' '; ++p)
        if (*p >= '1' && *p <= '9' && out.count < kMaxNotes) out.note[(size_t) out.count++] = noteAt (*p - '1') + octave;
    for (const char* q = std::strchr (p, ' '); q != nullptr && q[1] == '-'; q = std::strchr (q + 1, ' ')) ++out.ties;
    return out;
}
} // namespace mnm
