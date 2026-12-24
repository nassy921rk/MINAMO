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

int main (int argc, char** argv)
{
    for (const auto& r : kRhythms)
        for (const char* row : { r.comp, r.bass, r.rim, r.shaker, r.kick })
            check (std::strlen (row) == kPatternSteps, std::string ("row length: ") + r.name);
    check (static_cast<int> (kParams[p_progression].max) == kNumProgressions - 1, "progression range");
    check (static_cast<int> (kParams[p_rhythm].max) == kNumRhythms - 1, "rhythm range");

    // すべての進行 × リズムが、壊れず・大きすぎず・無音でもない
    float loudest = 0;
    for (int pr = 0; pr < kNumProgressions; ++pr)
        for (int rh = 0; rh < kNumRhythms; ++rh)
        {
            Engine e; Params p; p.progression = (float) pr; p.rhythm = (float) rh; p.play = 1;
            e.prepare (48000); e.setParams (p); e.setTransport (0, false, 0);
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
    if (argc > 1)
    {
        std::vector<float> out;
        Engine e; e.prepare (48000);
        const int songs[][2] = { { 0, 0 }, { 6, 4 } };
        for (auto& s : songs)
        {
            Params p; p.progression = (float) s[0]; p.rhythm = (float) s[1]; p.play = 1;
            e.setParams (p); e.setTransport (s[1] == 4 ? 108 : 118, false, 0);
            run (e, s[1] == 4 ? 9.0 : 16.3, &out);
            p.play = 0; e.setParams (p); run (e, 1.5, &out);
        }
        writeWav (std::string (argv[1]) + "/minamo_demo.wav", out, 48000);
    }
    std::printf (failures == 0 ? "ALL OK\n" : "%d FAILURES\n", failures);
    return failures == 0 ? 0 : 1;
}
