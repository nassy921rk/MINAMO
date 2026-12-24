// コード進行とリズムの一覧(計算で鳴らすための「楽譜」)
#pragma once

namespace mnm
{
struct Chord { const char* name; int bass; int notes[4]; };
struct Progression { const char* category; const char* name; Chord chords[4]; };

inline constexpr Progression kProgressions[] =
{
    { "SUNNY", "Sunny Terrace", { { "Fmaj7", 41, { 57, 60, 64, 67 } }, { "Em7",   40, { 55, 59, 62, 66 } }, { "Dm7",   38, { 53, 57, 60, 64 } }, { "G13",   43, { 53, 57, 59, 64 } } } },
    { "SUNNY", "Blue Pool",     { { "Cmaj7", 36, { 52, 55, 59, 62 } }, { "A7b9",  45, { 55, 58, 61, 64 } }, { "Dm7",   38, { 53, 57, 60, 64 } }, { "G7",    43, { 53, 57, 59, 62 } } } },
    { "SUNNY", "Palm Walk",     { { "Gmaj7", 43, { 54, 57, 59, 62 } }, { "Cmaj7", 36, { 52, 55, 59, 62 } }, { "Am7",   45, { 55, 59, 60, 64 } }, { "D9",    38, { 54, 57, 60, 64 } } } },
    { "NIGHT", "Night Lounge",  { { "Am9",   45, { 55, 59, 60, 64 } }, { "D9",    38, { 54, 57, 60, 64 } }, { "Gm9",   43, { 53, 57, 58, 62 } }, { "C13",   36, { 52, 57, 58, 62 } } } },
    { "NIGHT", "Moon Aquarium", { { "Ebmaj7",39, { 55, 58, 62, 65 } }, { "Abmaj7",44, { 55, 58, 60, 63 } }, { "Dm7b5", 38, { 53, 56, 60, 62 } }, { "G7b9",  43, { 53, 56, 59, 62 } } } },
    { "NIGHT", "Last Ferry",    { { "Dm9",   38, { 53, 57, 60, 64 } }, { "Bbmaj7",46, { 53, 57, 58, 62 } }, { "Gm7",   43, { 53, 58, 62, 65 } }, { "A7",    45, { 55, 57, 61, 64 } } } },
    { "MENU",  "Home Channel",  { { "Cmaj9", 36, { 55, 59, 62, 64 } }, { "Fmaj9", 41, { 55, 57, 60, 64 } }, { "Cmaj9", 36, { 55, 59, 62, 64 } }, { "G13",   43, { 53, 57, 59, 64 } } } },
    { "MENU",  "Save Point",    { { "Amaj7", 45, { 56, 59, 61, 64 } }, { "G#m7",  44, { 54, 59, 63, 66 } }, { "C#m7",  37, { 52, 56, 59, 63 } }, { "Dmaj7", 38, { 54, 57, 61, 64 } } } },
    { "MENU",  "Sunny Forecast",{ { "Bbmaj7",46, { 53, 57, 58, 62 } }, { "Gm7",   43, { 53, 58, 62, 65 } }, { "Cm9",   36, { 55, 58, 62, 63 } }, { "F13",   41, { 51, 55, 57, 62 } } } },
};
inline constexpr int kNumProgressions = static_cast<int> (sizeof (kProgressions) / sizeof (kProgressions[0]));

// 1小節 = 16ステップ、2小節で1周。 x=ふつう X=強め o=弱め .=なし
//   comp は左右の手の伴奏(長さは次の音まで)、bass はエレピの低音
struct Rhythm { const char* name; const char* comp; const char* bass; const char* rim; const char* shaker; const char* kick; };

inline constexpr Rhythm kRhythms[] =
{
    { "Bossa Nova 1", "x..x..x...x..x..x.x...x..x...x..", "X.....o.x.....o.X.....o.x.....o.", "x..x..x...x..x..x..x..x...x..x..",
                      "xoxoXoxoxoxoXoxoxoxoXoxoxoxoXoxo", "x..ox..ox..ox..ox..ox..ox..ox..o" },
    { "Bossa Nova 2", "x.x..x.x..x.x.....x..x.x..x..x..", "X.....o.x.....o.X.....o.x.....o.", "..x..x....x..x....x..x....x.x...",
                      "xoxoXoxoxoxoXoxoxoxoXoxoxoxoXoxo", "x..ox..ox..ox..ox..ox..ox..ox..o" },
    { "Soft Samba",   "x.x...x...x.x...x...x.x...x.x...", "x...X...x...X...x...X...x...X...", "x.x..x.x..x..x.xx.x..x.x..x..x..",
                      "xooXxooXxooXxooXxooXxooXxooXxooX", "o...x...o...x...o...x...o...x..." },
    { "Lounge Swing", "x.....x.........x.....x...x.....", "x...x...x...x...x...x...x...x...", "....x.......x.......x.......x...",
                      "x...x.o.x...x.o.x...x.o.x...x.o.", "o...o...o...o...o...o...o...o..." },
    { "Menu Pop",     "..x...x...x...x...x...x...x...x.", "x.......x.......x.......x.......", "....x.......x.......x.......x...",
                      "x.o.x.o.x.o.x.o.x.o.x.o.x.o.x.o.", "x.......x.x.....x.......x.x....." },
    { "Keys Only",    "x...............x...............", "x...............x...............", "................................",
                      "................................", "................................" },
};
inline constexpr int kNumRhythms = static_cast<int> (sizeof (kRhythms) / sizeof (kRhythms[0]));
inline constexpr int kPatternSteps = 32;
} // namespace mnm
