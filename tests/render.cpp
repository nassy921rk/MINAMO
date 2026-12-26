// 音の自動テストと、試聴用 WAV の書き出し(DAW 不要)
//   MinamoSoundTest [出力フォルダー]
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include "../Source/dsp/Engine.h"
using namespace mnm;

static int failures = 0;
static void check (bool ok, const std::string& what) { if (! ok) { ++failures; std::printf ("NG: %s\n", what.c_str()); } }

struct Stats { float peak = 0; double sum = 0; bool finite = true; long n = 0; };

static Stats run (Engine& e, double seconds, std::vector<float>* out = nullptr, double sr = 48000)
{
    Stats st; float l[256], r[256];
    long remain = static_cast<long> (seconds * sr);
    while (remain > 0)
    {
        const int n = static_cast<int> (std::min<long> (remain, 256));
        e.render (l, r, n);
        for (int i = 0; i < n; ++i)
            for (float v : { l[i], r[i] })
            {
                st.finite = st.finite && std::isfinite (v);
                st.peak = std::max (st.peak, std::fabs (v));
                st.sum += static_cast<double> (v) * v; ++st.n;
                if (out) out->push_back (v);
            }
        remain -= n;
    }
    return st;
}

static void writeWav (const std::string& path, const std::vector<float>& data, int sr)
{
    FILE* f = std::fopen (path.c_str(), "wb");
    if (! f) { check (false, "cannot write " + path); return; }
    auto u32 = [f] (std::uint32_t v) { std::fwrite (&v, 4, 1, f); };
    auto u16 = [f] (std::uint16_t v) { std::fwrite (&v, 2, 1, f); };
    const auto bytes = static_cast<std::uint32_t> (data.size() * 2);
    std::fwrite ("RIFF", 1, 4, f); u32 (36 + bytes); std::fwrite ("WAVEfmt ", 1, 8, f);
    u32 (16); u16 (1); u16 (2); u32 (static_cast<std::uint32_t> (sr)); u32 (static_cast<std::uint32_t> (sr * 4)); u16 (4); u16 (16);
    std::fwrite ("data", 1, 4, f); u32 (bytes);
    for (float v : data) u16 (static_cast<std::uint16_t> (static_cast<std::int16_t> (std::clamp (v, -1.0f, 1.0f) * 32767.0f)));
    std::fclose (f);
}

static void testSongEditing()
{
    Song s = Song::initial();
    check (s.count == 4 && s.totalSteps() == 64 && s.blocks[1].chord.name() == "Em7", "initial song");
    for (int i = 0; i < kNumProgressions; ++i)
    {
        Song t; t.loadProgression (i);
        for (int k = 0; k < t.count; ++k)
        {
            std::string expected = kProgressions[i].chords[k].name;
            const auto got = t.blocks[(size_t) k].chord.name();
            check (got.substr (got.size() - std::min<size_t> (got.size(), 2)) == expected.substr (expected.size() - std::min<size_t> (expected.size(), 2)),
                   "chord name " + expected + " -> " + got);
        }
    }
    // 位置をずらす: 重なった帯は削られる
    Block b = s.blocks[1]; b.start = 14;
    s.removeBlock (1); s.place (b);
    check (s.blocks[0].length == 14 && s.blocks[1].start == 14, "push chord earlier");
    int covered = 0;
    for (int i = 0; i < s.count; ++i) covered += s.blocks[(size_t) i].length;
    check (covered == 62, "gap stays where the chord was");
    check (s.addBlock (0) >= 0 && s.count == 5, "add fills gap");
    s.setBars (8);      check (s.totalSteps() == 128 && s.count == 10, "8 bars repeats");
    s.setBars (2);      check (s.totalSteps() == 32 && s.blocks[(size_t) s.count - 1].start < 32, "2 bars trims");
    s.setTimeSig (1);   check (s.totalSteps() == 24, "3/4");
    s.setTimeSig (3);   check (s.totalSteps() == 40, "5/4");

    Song r = Song::initial();
    r.blocks[2].chord.toggleNote (71); r.blocks[0].chord.inversion = 2; r.blocks[0].chord.spread = 1;
    Song back;
    check (Song::fromText (r.toText(), back) && back.toText() == r.toText(), "save text round trip");
    check (back.blocks[2].chord.name() == "Dm7*", "custom mark");
    check (! Song::fromText ("garbage", back) && ! Song::fromText ("1 0 4", back), "bad text rejected");

    for (int i = 0; i < r.count; ++i)
    {
        const auto ideas = ideasFor (r, i);
        check (ideas.size() >= 4, "ideas for every chord");
        for (const auto& idea : ideas)
        {
            Song t = r; applyIdea (t, i, idea);
            check (t.count == r.count + idea.parts - 1, "apply idea " + idea.label);
        }
    }
    // ずらしたコードは、升目が空でも頭で鳴る
    Song q = Song::initial();
    for (auto& l : q.lanes) l.fill (0);
    Block c = q.blocks[1]; c.start = 13; q.place (c);
    int hits = 0; Params p;
    eventsAt (q, p, 13, [&] (const Event&) { ++hits; });
    check (hits > 0, "pushed chord sounds");
}

static void testKeys()
{
    Song s = Song::initial();
    const auto original = s.toText();
    s.setKey (3);   // D
    check (s.blocks[0].chord.name() == "Gmaj7" && s.blocks[1].chord.name() == "F#m7", "transpose to D");
    for (int k = 1; k <= 12; ++k) s.setKey (k);
    s.setKey (0);
    check (s.toText() == original, "back to original without drift");
    s.setKey (6);   // F
    s.loadProgression (7);
    check (s.currentKey() == 5 && s.blocks[0].chord.name() == "Fmaj7", "preset loads in chosen key");
    Song back;
    check (Song::fromText (s.toText(), back) && back.toText() == s.toText() && back.keyChoice == 6, "key saved");
    Song old;
    check (Song::fromText ("1 0 1 0 0 0 0000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000", old) && old.keyChoice == 0, "old save readable");
    for (int i = 0; i < kNumProgressions; ++i)
        for (int k = 1; k <= 12; ++k)
        {
            Song t; t.setKey (k); t.loadProgression (i);
            check (t.currentKey() == k - 1, "key " + std::to_string (i));
        }
}

static void testArp()
{
    check (static_cast<int> (kParams[p_arp].max) == kNumArps - 1, "arp range");
    check (static_cast<int> (kParams[p_arpRate].max) == kNumArpRates - 1, "arp rate range");
    const std::array<int, kMaxNotes> chord { 52, 55, 59, 62 };
    Params p; p.bassOn = p.percOn = 0; p.arp = 1; p.arpRate = 3;
    check (arpTick (1, 1, chord, 4, 0).note[0] == 52 && arpTick (1, 1, chord, 4, 3).note[0] == 62 && arpTick (1, 2, chord, 4, 4).note[0] == 64, "arp up");
    check (arpTick (3, 1, chord, 4, 4).note[0] == 59, "arp up down");

    float loudest = 0;
    Song song = Song::initial(), waltz; waltz.loadRhythm (14); waltz.loadProgression (22);
    for (int a = 1; a < kNumArps; ++a)
        for (int rate = 0; rate < kNumArpRates; ++rate)
            for (int range = 0; range < kNumArpRanges; ++range)
                for (const Song* s : { &song, &waltz })
                {
                    p.arp = (float) a; p.arpRate = (float) rate; p.arpRange = (float) range; p.arpHold = range * 0.5f;
                    int notes = 0; bool good = true;
                    std::array<double, 128> busy {};
                    for (int step = 0; step < s->totalSteps(); ++step)
                        eventsAt (*s, p, step, [&] (const Event& e)
                        {
                            ++notes;
                            const double start = step + e.delay;
                            good = good && e.note >= 24 && e.note <= 127 && e.delay >= 0 && e.delay < 1.0f
                                        && start >= busy[(size_t) e.note] - 0.001 && start + e.length <= s->totalSteps() + 0.01;
                            busy[(size_t) e.note] = start + e.length;
                        });
                    check (good && notes > 4, std::string ("arp notes: ") + kArps[a].name);
                }
    for (int a = 1; a < kNumArps; ++a)
    {
        Engine e; Params q; q.play = 1; q.arp = (float) a; q.arpRate = 5; q.arpRange = 2; q.arpHold = 1;
        e.prepare (48000); e.setParams (q); e.setTransport (0, false, 0);
        const auto st = run (e, 4);
        loudest = std::max (loudest, st.peak);
        check (st.finite && st.peak < 0.99f && st.peak > 0.03f, std::string ("arp sound: ") + kArps[a].name);
    }
    std::printf ("arps: %d patterns, loudest peak %.2f\n", kNumArps - 1, loudest);
}

static void testParts()
{
    Parts parts = initialParts();
    parts[1].setTimeSig (1);
    const int a = parts[0].totalSteps(), b = parts[1].totalSteps();
    check (locate (parts, 0, 1, b + 3).part == 1 && locate (parts, 0, 1, b + 3).step == 3, "loop this part");
    check (locate (parts, 1, 0, a).part == 1 && locate (parts, 1, 0, a).step == 0 && locate (parts, 1, 0, a + b).part == 0, "A-B");
    check (locate (parts, 3, 0, a).part == 0 && locate (parts, 3, 0, 2 * a).part == 1 && locate (parts, 3, 0, 2 * a + b).part == 0, "AABA");
    check (static_cast<int> (kParams[p_form].max) == kNumForms - 1, "form range");
    Engine e; Params p; p.play = 1; p.form = 1;
    e.prepare (48000); e.setParams (p); e.setParts (parts, 0); e.setTransport (240, false, 0);
    run (e, 0.5); check (e.getPlayingPart() == 0 && e.getStep() >= 0, "playing A");
    run (e, a / 16.0 + 0.1); check (e.getPlayingPart() == 1 && e.getStep() == -1, "playing B, A shown");
}

static void testSoundsAndVolumes()
{
    static float Params::* const sound[6] = { &Params::sndKeys, &Params::sndVibes, &Params::sndMarimba, &Params::sndGtr, &Params::sndBass, &Params::sndPerc };
    static float Params::* const vol[6] = { &Params::volKeys, &Params::volVibes, &Params::volMarimba, &Params::volGtr, &Params::volBass, &Params::volPerc };
    static float Params::* const on[6] = { &Params::keysOn, &Params::vibesOn, &Params::marimbaOn, &Params::gtrOn, &Params::bassOn, &Params::percOn };
    for (int inst = 0; inst < 6; ++inst)
    {
        std::vector<float> first;
        for (int type = 0; type < kNumSounds; ++type)
        {
            Params p; p.keysOn = p.bassOn = p.percOn = 0; p.*on[inst] = 1; p.play = 1; p.room = p.water = 0; p.*sound[inst] = (float) type;
            auto render = [&] (const Params& q, std::vector<float>& out)
            {
                Engine e; e.prepare (48000); e.setParams (q); e.setTransport (0, false, 0);
                return run (e, 4, &out);
            };
            std::vector<float> data, quiet;
            const auto st = render (p, data);
            const std::string name = kSoundNames[inst][type];
            std::printf ("  %-10s peak %.3f\n", name.c_str(), st.peak);
            check (st.finite && st.peak > 0.02f && st.peak < 0.99f, "sound type " + name);
            if (type == 0) first = data;
            else
            {
                double diff = 0;
                for (size_t i = 0; i < data.size(); ++i) diff += std::fabs (data[i] - first[i]);
                check (diff / (double) data.size() > 0.0005, "sound type differs " + name);
            }
            p.*vol[inst] = 0;
            check (render (p, quiet).peak < 0.001f, "volume zero " + name);
        }
    }
    // 音量を全部最大にしても、割れない
    Engine e; Params p; p.play = p.volume = 1;
    p.keysOn = p.vibesOn = p.marimbaOn = p.gtrOn = p.bassOn = p.percOn = 1;
    for (auto v : vol) p.*v = 1;
    e.prepare (48000); e.setParams (p); e.setTransport (0, false, 0);
    const auto st = run (e, 8);
    check (st.finite && st.peak <= 1.0f, "all volumes max");
}

int main (int argc, char** argv)
{
    for (const auto& r : kRhythms)
        for (const char* row : { r.comp, r.bass, r.rim, r.shaker, r.kick })
            check (static_cast<int> (std::strlen (row)) == 2 * kStepsPerBar[r.timeSig], std::string ("row length: ") + r.name);
    check (static_cast<int> (kParams[p_progression].max) == kNumProgressions - 1, "progression range");
    check (static_cast<int> (kParams[p_rhythm].max) == kNumRhythms - 1, "rhythm range");

    // すべての進行 × リズムが、壊れず・大きすぎず・無音でもない
    float loudest = 0;
    for (int pr = 0; pr < kNumProgressions; ++pr)
        for (int rh = 0; rh < kNumRhythms; ++rh)
        {
            Engine e; Params p; p.play = 1;
            Song song; song.loadRhythm (rh); song.loadProgression (pr);
            e.prepare (48000); e.setParams (p); e.setSong (song); e.setTransport (0, false, 0);
            const auto st = run (e, 8.5);
            loudest = std::max (loudest, st.peak);
            check (st.finite && st.peak < 0.99f && std::sqrt (st.sum / (double) st.n) > 0.01, "sound " + std::to_string (pr) + "/" + std::to_string (rh));
        }
    std::printf ("all songs: loudest peak %.2f\n", loudest);

    // 止めたら静かになる / つまみ全開でも壊れない / サンプルレート違い
    for (double sr : { 44100.0, 96000.0 })
    {
        Engine e; Params p; p.sparkle = p.water = p.air = p.swing = p.room = p.volume = 1; p.play = 1;
        e.prepare (sr); e.setParams (p); e.setTransport (200, false, 0);
        for (int n = 30; n < 90; ++n) e.noteOn (n, 1.0f);
        const auto st = run (e, 3, nullptr, sr);
        check (st.finite && st.peak <= 1.0f, "extreme settings");
        for (int n = 30; n < 90; ++n) e.noteOff (n);
        p.play = 0; e.setParams (p); e.setTransport (200, false, 0);
        run (e, 8, nullptr, sr);
        check (run (e, 1, nullptr, sr).peak < 0.002f, "silence after stop");
    }
    // 内蔵の音を OFF にすると、シーケンサは鳴らない(鍵盤は鳴る)
    {
        Engine e; Params p; p.play = 1; p.seqSound = 0;
        e.prepare (48000); e.setParams (p); e.setTransport (0, false, 0);
        check (run (e, 2).peak < 0.001f, "built-in off is silent");
        e.noteOn (60, 0.8f);
        check (run (e, 1).peak > 0.02f, "keys still play");
    }
    // DAW の再生開始が少し後ろにずれても、先頭の音が鳴る
    {
        Engine e; Params p;
        e.prepare (48000); e.setParams (p); e.setTransport (120, true, 0.03);
        check (run (e, 0.1).peak > 0.02f, "first beat not lost");
    }
    // 楽器ごと: 自動伴奏だけでも、鍵盤でも鳴る。離すと消える
    for (int inst = 0; inst < kNumInstruments; ++inst)
    {
        Engine e; Params p; p.keySound = (float) inst; p.keysOn = p.bassOn = p.percOn = 0;
        e.prepare (48000); e.setParams (p); e.setTransport (0, false, 0);
        e.noteOn (inst == kBass ? 40 : 64, 0.9f, 0, -1, inst);
        const auto st = run (e, 0.3);
        std::printf ("%-10s keys peak %.3f\n", kInstrumentNames[inst], st.peak);
        check (st.finite && st.peak > 0.03f, std::string ("keys sound: ") + kInstrumentNames[inst]);
        e.noteOff (inst == kBass ? 40 : 64);
        run (e, 4);
        check (run (e, 0.5).peak < 0.003f, std::string ("note ends: ") + kInstrumentNames[inst]);
    }
    for (auto field : { &Params::keysOn, &Params::vibesOn, &Params::marimbaOn, &Params::gtrOn, &Params::bassOn })
    {
        Engine e; Params p; p.keysOn = p.bassOn = p.percOn = 0; p.*field = 1; p.play = 1;
        e.prepare (48000); e.setParams (p); e.setTransport (0, false, 0);
        check (run (e, 4).peak > 0.03f, "auto part sounds");
    }
    {
        Engine e; Params p; p.keysOn = p.vibesOn = p.marimbaOn = p.gtrOn = p.bassOn = p.percOn = p.volume = p.play = 1;
        e.prepare (48000); e.setParams (p); e.setTransport (0, false, 0);
        const auto st = run (e, 8);
        std::printf ("full band peak %.2f\n", st.peak);
        check (st.finite && st.peak < 0.99f, "full band");
    }
    testSongEditing();
    testKeys();
    testArp();
    testParts();
    testSoundsAndVolumes();
    if (argc > 1)
    {
        std::vector<float> out;
        Engine e; e.prepare (48000);
        const int songs[][2] = { { 0, 0 }, { 21, 6 }, { 6, 14 } };
        const int arps[] = { 0, 16, 29 };
        int which = 0;
        for (auto& s : songs)
        {
            Params p; p.play = 1; p.arp = (float) arps[which++];
            if (which == 3) { p.sndKeys = 1; p.sndMarimba = 2; p.sndBass = 3; p.sndPerc = 1; }
            if (which == 2) { p.sndKeys = 3; p.sndVibes = 2; p.sndGtr = 3; }
            Song song; song.loadRhythm (s[1]); song.loadProgression (s[0]); e.setSong (song);
            p.vibesOn = s[0] != 0 ? 1.0f : 0.0f; p.gtrOn = s[0] != 6 ? 1.0f : 0.0f; p.marimbaOn = s[0] == 6 ? 1.0f : 0.0f;
            e.setParams (p); e.setTransport (s[1] == 4 ? 108 : 118, false, 0);
            run (e, s[1] == 4 ? 9.0 : 16.3, &out);
            p.play = 0; e.setParams (p); run (e, 1.5, &out);
        }
        writeWav (std::string (argv[1]) + "/minamo_demo.wav", out, 48000);
    }
    std::printf (failures == 0 ? "ALL OK\n" : "%d FAILURES\n", failures);
    return failures == 0 ? 0 : 1;
}
