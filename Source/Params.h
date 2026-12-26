// 設定の一覧。音・画面・保存・MIDI LEARN のすべてがここを参照します(1行足せば全体に反映)。
#pragma once

namespace mnm
{
// X(名前, 画面の表示名, 種類, 最小, 最大, 初期値)
//   種類: 0=つまみ(0〜100%)  1=ON/OFF  2=一覧から選ぶ  3=テンポ
#define MNM_PARAMS(X) \
    X(sparkle,     "SPARKLE",     0,  0.0f,   1.0f,   0.6f)  \
    X(water,       "WATER",       0,  0.0f,   1.0f,   0.4f)  \
    X(air,         "AIR",         0,  0.0f,   1.0f,   0.5f)  \
    X(swing,       "SWING",       0,  0.0f,   1.0f,   0.15f) \
    X(room,        "ROOM",        0,  0.0f,   1.0f,   0.35f) \
    X(volume,      "VOLUME",      0,  0.0f,   1.0f,   0.75f) \
    X(tempo,       "TEMPO",       3, 60.0f, 200.0f, 118.0f)  \
    X(progression, "CHORDS",      2,  0.0f,  26.0f,   0.0f)  \
    X(rhythm,      "RHYTHM",      2,  0.0f,  17.0f,   0.0f)  \
    X(play,        "PLAY",        1,  0.0f,   1.0f,   0.0f)  \
    X(keysOn,      "E.PIANO",     1,  0.0f,   1.0f,   1.0f)  \
    X(percOn,      "PERC",        1,  0.0f,   1.0f,   1.0f)  \
    X(seqSound,    "BUILT-IN",    1,  0.0f,   1.0f,   1.0f)  \
    X(vibesOn,     "VIBES",       1,  0.0f,   1.0f,   0.0f)  \
    X(marimbaOn,   "MARIMBA",     1,  0.0f,   1.0f,   0.0f)  \
    X(gtrOn,       "NYLON GTR",   1,  0.0f,   1.0f,   0.0f)  \
    X(bassOn,      "BASS",        1,  0.0f,   1.0f,   1.0f)  \
    X(keySound,    "KEY SOUND",   2,  0.0f,   4.0f,   0.0f)  \
    X(human,       "HUMAN",       0,  0.0f,   1.0f,   0.2f)  \
    X(key,         "KEY",         2,  0.0f,  12.0f,   0.0f)  \
    X(arp,         "ARP",         2,  0.0f,  37.0f,   0.0f)  \
    X(arpRate,     "ARP SPEED",   2,  0.0f,   5.0f,   1.0f)  \
    X(arpRange,    "ARP RANGE",   2,  0.0f,   2.0f,   0.0f)  \
    X(arpHold,     "HOLD",        0,  0.0f,   1.0f,   0.5f)  \
    X(volKeys,    "E.PIANO VOL", 0,  0.0f,   1.0f,   0.75f)  \
    X(volVibes,   "VIBES VOL", 0,  0.0f,   1.0f,   0.75f)  \
    X(volMarimba, "MARIMBA VOL", 0,  0.0f,   1.0f,   0.75f)  \
    X(volGtr,     "GUITAR VOL", 0,  0.0f,   1.0f,   0.75f)  \
    X(volBass,    "BASS VOL", 0,  0.0f,   1.0f,   0.75f)  \
    X(volPerc,    "PERC VOL", 0,  0.0f,   1.0f,   0.75f)  \
    X(sndKeys,    "E.PIANO SOUND", 2,  0.0f,   3.0f,   0.0f)  \
    X(sndVibes,   "VIBES SOUND", 2,  0.0f,   3.0f,   0.0f)  \
    X(sndMarimba, "MARIMBA SOUND", 2,  0.0f,   3.0f,   0.0f)  \
    X(sndGtr,     "GUITAR SOUND", 2,  0.0f,   3.0f,   0.0f)  \
    X(sndBass,    "BASS SOUND", 2,  0.0f,   3.0f,   0.0f)  \
    X(sndPerc,    "PERC SOUND", 2,  0.0f,   3.0f,   0.0f)  \
    X(form,       "SONG FORM", 2,  0.0f,   5.0f,   0.0f)

struct Params
{
#define MNM_FIELD(id, label, kind, lo, hi, def) float id = def;
    MNM_PARAMS (MNM_FIELD)
#undef MNM_FIELD
};

struct ParamInfo
{
    const char* id;
    const char* label;
    int kind;
    float min, max, def;
    float Params::* field;
};

inline constexpr ParamInfo kParams[] =
{
#define MNM_INFO(id, label, kind, lo, hi, def) { #id, label, kind, lo, hi, def, &Params::id },
    MNM_PARAMS (MNM_INFO)
#undef MNM_INFO
};

inline constexpr int kNumParams = static_cast<int> (sizeof (kParams) / sizeof (kParams[0]));

enum ParamIndex
{
#define MNM_ENUM(id, label, kind, lo, hi, def) p_##id,
    MNM_PARAMS (MNM_ENUM)
#undef MNM_ENUM
};
} // namespace mnm
