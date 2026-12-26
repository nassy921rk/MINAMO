// 楽器ごとの音色の名前(0 番がもとの音)
#pragma once
namespace mnm
{
inline constexpr int kNumParts6 = 6, kNumSounds = 4;   // 6 = E.PIANO, VIBES, MARIMBA, GUITAR, BASS, PERC
inline constexpr const char* kSoundNames[kNumParts6][kNumSounds] =
{
    { "Glass",      "Mellow",     "Reed",    "Bell" },
    { "Vibes",      "Glocken",    "Celesta", "Glass Pad" },
    { "Marimba",    "Xylophone",  "Kalimba", "Drop" },
    { "Nylon",      "Steel",      "Muted",   "Harp" },
    { "Round",      "Sub",        "Pluck",   "Upright" },
    { "Bossa Kit",  "Soft Brush", "Digital", "Water" },
};
} // namespace mnm
