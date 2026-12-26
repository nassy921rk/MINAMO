// 曲のデータ(コードの帯とリズムの升目)と、その編集。JUCE を使わないので単体でテストできます。
#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>
#include "Songs.h"

namespace mnm
{
inline constexpr int kMaxSteps = 160, kMaxBlocks = 64, kMaxNotes = 8;
inline constexpr int kNumTimeSigs = 4;
inline constexpr int kStepsPerBar[kNumTimeSigs] = { 16, 12, 12, 20 };
inline constexpr const char* kTimeSigNames[kNumTimeSigs] = { "4/4", "3/4", "6/8", "5/4" };

enum Lane { laneKeys = 0, laneGuitar, laneBass, laneRim, laneShaker, laneKick, kNumLanes };
inline constexpr const char* kLaneNames[kNumLanes] = { "E.PIANO", "GUITAR", "BASS", "RIM", "SHAKER", "KICK" };

// ── コードの種類(根音からの距離。根音はベースが受け持つので、省くものがあります) ──
struct Quality { const char* suffix; int count; int iv[4]; };
inline constexpr Quality kQualities[] =
{
    { "maj7", 4, { 4, 7, 11, 0 } }, { "maj9", 4, { 4, 7, 11, 2 } }, { "6",    4, { 4, 7, 9, 0 } },  { "add9", 4, { 4, 7, 2, 0 } },  { "",     3, { 4, 7, 0, 0 } },
    { "m7",   4, { 3, 7, 10, 0 } }, { "m9",   4, { 3, 7, 10, 2 } }, { "m11",  4, { 3, 10, 2, 5 } }, { "m6",   4, { 3, 7, 9, 0 } },  { "m",    3, { 3, 7, 0, 0 } },
    { "7",    4, { 4, 7, 10, 0 } }, { "9",    4, { 4, 7, 10, 2 } }, { "13",   4, { 4, 10, 2, 9 } }, { "7b9",  4, { 4, 7, 10, 1 } }, { "7#9",  4, { 4, 7, 10, 3 } },
    { "7b13", 4, { 4, 10, 1, 8 } }, { "7#5",  4, { 4, 8, 10, 0 } }, { "7sus4",4, { 5, 7, 10, 2 } }, { "11",   4, { 10, 2, 5, 7 } }, { "dim7", 4, { 0, 3, 6, 9 } },
    { "m7b5", 4, { 3, 6, 10, 0 } },
};
inline constexpr int kNumQualities = static_cast<int> (sizeof (kQualities) / sizeof (kQualities[0]));
inline constexpr const char* kPitchNames[12] = { "C", "Db", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" };

inline int pc (int n) { return ((n % 12) + 12) % 12; }
inline int qualityIndex (const std::string& suffix)
{
    for (int i = 0; i < kNumQualities; ++i) if (suffix == kQualities[i].suffix) return i;
    return 0;
}

struct ChordData
{
    int root = 0, quality = 0, bass = 36;
    int inversion = 0, spread = 0, octave = 0;    // spread: 0=close 1=open 2=wide
    bool custom = false;                          // 構成音を手で変えた
    int count = 0;
    std::array<int, kMaxNotes> base {};           // 変形する前の音

    // 実際に鳴らす音(低い順)
    int voicing (std::array<int, kMaxNotes>& out) const
    {
        for (int i = 0; i < count; ++i) out[(size_t) i] = base[(size_t) i];
        std::sort (out.begin(), out.begin() + count);
        for (int i = 0; i < inversion && count > 1; ++i) { out[0] += 12; std::sort (out.begin(), out.begin() + count); }
        for (int i = 0; i > inversion && count > 1; --i) { out[(size_t) count - 1] -= 12; std::sort (out.begin(), out.begin() + count); }
        if (spread >= 1 && count >= 3) out[(size_t) count - 2] -= 12;
        if (spread >= 2 && count >= 3) out[(size_t) count - 1] += 12;
        for (int i = 0; i < count; ++i) out[(size_t) i] = std::clamp (out[(size_t) i] + 12 * octave, 24, 96);
        std::sort (out.begin(), out.begin() + count);
        return count;
    }

    std::string name() const
    {
        std::string s = std::string (kPitchNames[root]) + kQualities[quality].suffix;
        if (pc (bass) != root) s += std::string ("/") + kPitchNames[pc (bass)];
        if (custom) s += "*";
        return s;
    }

    // 根音と種類から、まとまりのよい高さに音を並べる
    void build (int newRoot, int newQuality)
    {
        const bool slash = count > 0 && pc (bass) != root;
        root = pc (newRoot); quality = std::clamp (newQuality, 0, kNumQualities - 1);
        const auto& q = kQualities[quality];
        count = q.count; custom = false; inversion = 0; spread = 0;
        for (int i = 0; i < count; ++i) base[(size_t) i] = 52 + pc (root + q.iv[i] - 52);
        if (! slash) bass = 36 + root;
    }

    // いまの形を土台にしてから、音を足す/抜く
    void toggleNote (int note)
    {
        std::array<int, kMaxNotes> v {};
        int n = voicing (v);
        inversion = spread = octave = 0;
        const auto it = std::find (v.begin(), v.begin() + n, note);
        if (it != v.begin() + n) { if (n > 1) { std::copy (it + 1, v.begin() + n, it); --n; } }
        else if (n < kMaxNotes) v[(size_t) n++] = note;
        base = v; count = n; custom = true;
    }
};

struct Block { int start = 0, length = 16; ChordData chord; };

struct Song
{
    int timeSig = 0, bars = 4, progression = 0, rhythm = 0;
    int keyChoice = 0;   // 0=ORIGINAL(進行そのままのキー) 1〜12=C〜B
    int shift = 0;       // もとのキーから何半音ずらしているか(-5〜+6)
    int count = 0;
    std::array<Block, kMaxBlocks> blocks {};
    std::array<std::array<std::uint8_t, kMaxSteps>, kNumLanes> lanes {};   // 0=なし 1=弱 2=ふつう 3=強

    int stepsPerBar() const { return kStepsPerBar[timeSig]; }
    int totalSteps() const  { return bars * stepsPerBar(); }

    int blockAt (int step) const
    {
        for (int i = 0; i < count; ++i)
            if (step >= blocks[(size_t) i].start && step < blocks[(size_t) i].start + blocks[(size_t) i].length) return i;
        return -1;
    }

    void sort() { std::sort (blocks.begin(), blocks.begin() + count, [] (const Block& a, const Block& b) { return a.start < b.start; }); }

    void removeBlock (int i)
    {
        if (i < 0 || i >= count) return;
        for (int k = i; k < count - 1; ++k) blocks[(size_t) k] = blocks[(size_t) k + 1];
        --count;
    }

    void append (const Block& b) { if (count < kMaxBlocks) blocks[(size_t) count++] = b; }

    // 帯を置く。重なる帯は削る。置いた帯の番号を返す
    int place (Block b)
    {
        const int total = totalSteps();
        b.length = std::clamp (b.length, 1, total);
        b.start = std::clamp (b.start, 0, total - b.length);
        const int end = b.start + b.length;
        Song out = *this; out.count = 0;
        for (int i = 0; i < count; ++i)
        {
            const Block o = blocks[(size_t) i];
            const int oEnd = o.start + o.length;
            if (oEnd <= b.start || o.start >= end) { out.append (o); continue; }
            if (o.start < b.start) { Block left = o; left.length = b.start - o.start; out.append (left); }
            if (oEnd > end)        { Block right = o; right.start = end; right.length = oEnd - end; out.append (right); }
        }
        out.append (b);
        out.sort();
        *this = out;
        for (int i = 0; i < count; ++i) if (blocks[(size_t) i].start == b.start) return i;
        return -1;
    }

    // すき間があればそこへ、なければ選んでいる帯を半分にして足す
    int addBlock (int selected)
    {
        for (int s = 0; s < totalSteps(); ++s)
            if (blockAt (s) < 0)
            {
                int len = 1;
                while (len < stepsPerBar() && s + len < totalSteps() && blockAt (s + len) < 0) ++len;
                Block b; b.start = s; b.length = len;
                if (selected >= 0 && selected < count) b.chord = blocks[(size_t) selected].chord; else b.chord.build (0, 0);
                return place (b);
            }
        if (selected < 0 || selected >= count || blocks[(size_t) selected].length < 2) return selected;
        Block b = blocks[(size_t) selected];
        const int half = b.length / 2;
        b.start += b.length - half; b.length = half;
        return place (b);
    }

    void setTimeSig (int sig)
    {
        sig = std::clamp (sig, 0, kNumTimeSigs - 1);
        const int oldBar = stepsPerBar(), newBar = kStepsPerBar[sig];
        const Song before = *this;
        timeSig = sig;
        for (auto& l : lanes) l.fill (0);
        for (int lane = 0; lane < kNumLanes; ++lane)
            for (int bar = 0; bar < bars; ++bar)
                for (int s = 0; s < newBar; ++s)
                    lanes[(size_t) lane][(size_t) (bar * newBar + s)] = before.lanes[(size_t) lane][(size_t) (bar * oldBar + s % oldBar)];
        count = 0;
        for (int i = 0; i < before.count; ++i)
        {
            Block b = before.blocks[(size_t) i];
            const int end = (b.start + b.length) * newBar / oldBar;
            b.start = b.start * newBar / oldBar;
            b.length = std::max (1, end - b.start);
            append (b);
        }
    }

    // 小節を増やすときは、いまの中身をくり返して埋める
    void setBars (int newBars)
    {
        newBars = std::clamp (newBars, 1, 8);
        const int oldTotal = totalSteps(), oldCount = count;
        bars = newBars;
        const int total = totalSteps();
        for (auto& l : lanes)
            for (int s = oldTotal; s < kMaxSteps; ++s) l[(size_t) s] = s < total ? l[(size_t) (s % oldTotal)] : std::uint8_t (0);
        for (int offset = oldTotal; offset < total; offset += oldTotal)
            for (int i = 0; i < oldCount; ++i)
            {
                Block b = blocks[(size_t) i]; b.start += offset;
                if (b.start < total) { b.length = std::min (b.length, total - b.start); append (b); }
            }
        for (int i = count - 1; i >= 0; --i)
        {
            auto& b = blocks[(size_t) i];
            if (b.start >= total) removeBlock (i);
            else b.length = std::min (b.length, total - b.start);
        }
        sort();
    }

    int nativeKey() const  { return kProgressionKeys[std::clamp (progression, 0, kNumProgressions - 1)]; }
    int currentKey() const { return pc (nativeKey() + shift); }

    // すべてのコードをまとめて移調する。もとのキーからの差で管理するので、何度変えても音がずれていかない
    void setKey (int choice)
    {
        keyChoice = std::clamp (choice, 0, 12);
        int target = keyChoice == 0 ? 0 : pc (keyChoice - 1 - nativeKey());
        if (target > 6) target -= 12;
        const int d = target - shift;
        shift = target;
        if (d == 0) return;
        for (int i = 0; i < count; ++i)
        {
            auto& c = blocks[(size_t) i].chord;
            c.root = pc (c.root + d);
            c.bass = 36 + pc (c.bass + d);
            for (int k = 0; k < c.count; ++k) c.base[(size_t) k] += d;
        }
    }

    void loadRhythm (int index)
    {
        rhythm = std::clamp (index, 0, kNumRhythms - 1);
        const auto& r = kRhythms[rhythm];
        if (r.timeSig != timeSig) setTimeSig (r.timeSig);
        const char* rows[kNumLanes] = { r.comp, r.comp, r.bass, r.rim, r.shaker, r.kick };
        const int loop = 2 * stepsPerBar();
        for (auto& l : lanes) l.fill (0);
        for (int lane = 0; lane < kNumLanes; ++lane)
            for (int s = 0; s < totalSteps(); ++s)
            {
                const char c = rows[lane][s % loop];
                lanes[(size_t) lane][(size_t) s] = c == 'X' ? 3 : c == 'x' ? 2 : c == 'o' ? 1 : 0;
            }
    }

    void loadProgression (int index)
    {
        progression = std::clamp (index, 0, kNumProgressions - 1);
        const auto& p = kProgressions[progression];
        int n = 0; while (n < 8 && p.chords[n].name != nullptr) ++n;
        if (bars < 4) setBars (4);
        const int each = n > 4 ? stepsPerBar() / 2 : stepsPerBar();
        count = 0;
        for (int start = 0, i = 0; start < totalSteps() && count < kMaxBlocks; start += each, ++i)
        {
            const auto& src = p.chords[i % n];
            Block b; b.start = start; b.length = std::min (each, totalSteps() - start);
            const std::string name = src.name;
            const size_t split = name.size() > 1 && (name[1] == '#' || name[1] == 'b') ? 2 : 1;
            b.chord.root = pc (src.bass);
            b.chord.quality = qualityIndex (name.substr (split));
            b.chord.bass = src.bass;
            b.chord.count = 4;
            for (int k = 0; k < 4; ++k) b.chord.base[(size_t) k] = src.notes[k];
            append (b);
        }
        shift = 0;
        setKey (keyChoice);   // 選んでいるキーに合わせる
    }

    static Song initial()
    {
        Song s;
        s.loadRhythm (0);
        s.loadProgression (0);
        return s;
    }

    // ── 保存用の文字列 ──
    std::string toText() const
    {
        std::string t = "2";
        auto put = [&t] (int v) { t += ' '; t += std::to_string (v); };
        for (int v : { timeSig, bars, progression, rhythm, keyChoice, shift, count }) put (v);
        for (int i = 0; i < count; ++i)
        {
            const auto& b = blocks[(size_t) i]; const auto& c = b.chord;
            for (int v : { b.start, b.length, c.root, c.quality, c.bass, c.inversion, c.spread, c.octave, c.custom ? 1 : 0, c.count }) put (v);
            for (int k = 0; k < c.count; ++k) put (c.base[(size_t) k]);
        }
        t += ' ';
        for (const auto& l : lanes)
            for (int s = 0; s < totalSteps(); ++s) t += static_cast<char> ('0' + l[(size_t) s]);
        return t;
    }

    static bool fromText (const std::string& text, Song& out)
    {
        const char* p = text.c_str();
        bool ok = true;
        auto get = [&] (int lo, int hi)
        {
            char* end = nullptr;
            const long v = std::strtol (p, &end, 10);
            if (end == p) { ok = false; return lo; }
            p = end;
            return static_cast<int> (std::clamp (v, static_cast<long> (lo), static_cast<long> (hi)));
        };
        const int version = get (0, 99);
        if (version != 1 && version != 2) return false;
        Song s;
        s.timeSig = get (0, kNumTimeSigs - 1); s.bars = get (1, 8);
        s.progression = get (0, kNumProgressions - 1); s.rhythm = get (0, kNumRhythms - 1);
        if (version >= 2) { s.keyChoice = get (0, 12); s.shift = get (-5, 6); }
        const int n = get (0, kMaxBlocks);
        for (int i = 0; i < n && ok; ++i)
        {
            Block b; auto& c = b.chord;
            b.start = get (0, s.totalSteps() - 1); b.length = get (1, s.totalSteps() - b.start);
            c.root = get (0, 11); c.quality = get (0, kNumQualities - 1); c.bass = get (0, 127);
            c.inversion = get (-3, 3); c.spread = get (0, 2); c.octave = get (-2, 2); c.custom = get (0, 1) != 0;
            c.count = get (1, kMaxNotes);
            for (int k = 0; k < c.count; ++k) c.base[(size_t) k] = get (0, 127);
            s.append (b);
        }
        while (*p == ' ') ++p;
        for (auto& l : s.lanes)
            for (int i = 0; i < s.totalSteps() && ok; ++i)
            {
                if (*p < '0' || *p > '3') { ok = false; break; }
                l[(size_t) i] = static_cast<std::uint8_t> (*p++ - '0');
            }
        if (ok) out = s;
        return ok;
    }
};

// ── A/B の2部構成 ──
inline constexpr int kNumParts = 2;
using Parts = std::array<Song, kNumParts>;
struct Form { const char* name; const char* order; };   // order が空なら、いま編集している方だけをくり返す
inline constexpr Form kForms[] =
{
    { "Loop this part", "" }, { "A - B", "AB" }, { "A - A - B - B", "AABB" }, { "A - A - B - A", "AABA" },
    { "A - A - A - B", "AAAB" }, { "A - B - B - A", "ABBA" },
};
inline constexpr int kNumForms = static_cast<int> (sizeof (kForms) / sizeof (kForms[0]));

// 演奏される順の並び(0=A, 1=B)
inline int formSections (int form, int editPart, std::array<int, 8>& out)
{
    const char* order = kForms[std::clamp (form, 0, kNumForms - 1)].order;
    if (*order == 0) { out[0] = editPart; return 1; }
    int n = 0;
    for (; order[n] != 0 && n < 8; ++n) out[(size_t) n] = order[n] - 'A';
    return n;
}

struct Where { int part = 0, step = 0; };

// 通しで数えた升目が、どちらの何番目か
inline Where locate (const Parts& parts, int form, int editPart, long step)
{
    std::array<int, 8> order {};
    const int n = formSections (form, editPart, order);
    long total = 0;
    for (int i = 0; i < n; ++i) total += parts[(size_t) order[(size_t) i]].totalSteps();
    long s = step % total;
    for (int i = 0; i < n; ++i)
    {
        const int len = parts[(size_t) order[(size_t) i]].totalSteps();
        if (s < len) return { order[(size_t) i], static_cast<int> (s) };
        s -= len;
    }
    return { editPart, 0 };
}

inline Parts initialParts()
{
    Parts p { Song::initial(), Song::initial() };
    p[1].loadProgression (1);
    return p;
}

// ── おしゃれコードの提案 ──
struct Idea { std::string label, why; int parts = 1; std::array<ChordData, 2> chord {}; };

inline std::vector<Idea> ideasFor (const Song& song, int index)
{
    std::vector<Idea> out;
    if (index < 0 || index >= song.count) return out;
    const ChordData now = song.blocks[(size_t) index].chord;
    const ChordData next = song.blocks[(size_t) ((index + 1) % song.count)].chord;
    const bool splittable = song.blocks[(size_t) index].length >= 2;

    auto make = [] (int root, const char* q) { ChordData c; c.build (root, qualityIndex (q)); return c; };
    auto one = [&] (const ChordData& c, const char* why)
    {
        if (c.name() == now.name()) return;
        Idea i; i.label = c.name(); i.why = why; i.chord[0] = c; out.push_back (i);
    };
    auto two = [&] (const ChordData& a, const ChordData& b, const char* why)
    {
        if (! splittable) return;
        Idea i; i.label = a.name() + "  " + b.name(); i.why = why; i.parts = 2; i.chord = { a, b }; out.push_back (i);
    };

    const std::string s = kQualities[now.quality].suffix;
    const bool dim = s == "dim7" || s == "m7b5";
    const bool minor = ! dim && ! s.empty() && s[0] == 'm' && s.compare (0, 3, "maj") != 0;
    const bool major = ! dim && ! minor && (s.empty() || s == "6" || s == "add9" || s.compare (0, 3, "maj") == 0);
    const std::string ns = kQualities[next.quality].suffix;
    const bool nextMinor = ! ns.empty() && ns[0] == 'm' && ns.compare (0, 3, "maj") != 0;
    const int r = now.root;

    if (major)      { one (make (r, s == "maj9" ? "6" : "maj9"), "more sparkle"); one (make (r + 9, "m9"), "gentle relative"); one (make (r + 4, "m7"), "floating"); two (make (r, "maj7"), make (r, "m6"), "bittersweet turn"); }
    else if (minor) { one (make (r, s == "m9" ? "m11" : "m9"), "wider and softer"); one (make (r + 3, "maj7"), "brighter cousin"); one (make (r, "m6"), "retro cafe"); }
    else if (dim)   { one (make (r, s == "dim7" ? "m7b5" : "dim7"), "other shade"); one (make (r + 8, "7b9"), "stronger pull"); }
    else            { one (make (r + 6, "9"), "tritone sub"); one (make (r, "7sus4"), "soft and floating"); one (make (r, s == "13" ? "7b13" : "13"), "lounge colour"); one (make (r, s == "7b9" ? "7#9" : "7b9"), "a little tension"); }

    two (make (next.root + 2, nextMinor ? "m7b5" : "m7"), make (next.root + 7, nextMinor ? "7b9" : "9"), "walk in (ii - V)");
    two (now, make (next.root - 1, "dim7"), "passing chord");
    two (now, make (next.root + 1, "9"), "slide from above");
    if (out.size() > 6) out.resize (6);
    return out;
}

// 提案を当てはめる(2つの場合は帯を半分に分ける)
inline void applyIdea (Song& song, int index, const Idea& idea)
{
    if (index < 0 || index >= song.count) return;
    if (idea.parts == 1) { song.blocks[(size_t) index].chord = idea.chord[0]; return; }
    Block second = song.blocks[(size_t) index];
    if (second.length < 2) return;
    const int half = second.length / 2;
    second.start += second.length - half; second.length = half; second.chord = idea.chord[1];
    song.blocks[(size_t) index].chord = idea.chord[0];
    song.place (second);
}
} // namespace mnm
