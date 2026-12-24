// 音を作る部分(JUCE を使わないので、単体でテストできます)
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>
#include "../Params.h"
#include "Songs.h"

namespace mnm
{
inline constexpr float kTwoPi = 6.28318530717959f;

struct Noise
{
    std::uint32_t s = 0x2468ace1u;
    float next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return static_cast<float> (s >> 8) * (2.0f / 16777216.0f) - 1.0f; }
};

struct LowPass
{
    float z = 0, a = 1;
    void set (float hz, float sr) { a = 1.0f - std::exp (-kTwoPi * std::min (hz, sr * 0.45f) / sr); }
    float run (float x) { z += a * (x - z); if (std::fabs (z) < 1.0e-15f) z = 0; return z; }
};

// エレピ1音(FM方式: 丸い胴の音 + 短い「チン」という金属音)
struct Voice
{
    bool active = false, held = false, sustained = false;
    int note = -1, source = 0;          // source: 0=鍵盤/MIDI  1=自動伴奏
    float vel = 0, env = 0, attack = 0, modEnv = 0, tineEnv = 0, release = 1;
    float ph = 0, mod = 0, tine = 0, inc = 0, decay = 1, modDecay = 1, tineDecay = 1, pan = 0;
    long samplesLeft = -1;              // 自動伴奏の長さ
    std::uint64_t age = 0;
};

class Engine
{
public:
    static constexpr int kVoices = 32;

    void prepare (double sampleRate)
    {
        sr = static_cast<float> (sampleRate);
        chorusBuf.assign (static_cast<size_t> (sr * 0.06f) + 4, 0.0f);
        chorusBufR = chorusBuf;
        const float combMs[4] = { 29.7f, 37.1f, 41.1f, 43.7f };
        const float apMs[2] = { 5.0f, 1.7f };
        for (int ch = 0; ch < 2; ++ch)
        {
            for (int i = 0; i < 4; ++i) { comb[ch][i].assign (static_cast<size_t> (sr * (combMs[i] + ch * 1.3f) * 0.001f) + 1, 0.0f); combPos[ch][i] = 0; combLp[ch][i] = {}; combLp[ch][i].set (5500.0f, sr); }
            for (int i = 0; i < 2; ++i) { ap[ch][i].assign (static_cast<size_t> (sr * (apMs[i] + ch * 0.4f) * 0.001f) + 1, 0.0f); apPos[ch][i] = 0; }
            airLp[ch] = {}; airLp[ch].set (4500.0f, sr);
        }
        shakerLp = {}; shakerLp.set (9500.0f, sr); shakerHp = {}; shakerHp.set (4200.0f, sr);
        chorusPos = 0; lfo = 0; position = 0; lastStep = -1; wasRunning = false;
        allSoundOff();
        volumeNow = params.volume;
    }

    void setParams (const Params& p) { params = p; }

    // hostBpm = 0 は「DAW のテンポ不明」。hostPlaying のときは DAW の位置に合わせる
    void setTransport (double hostBpm, bool hostPlaying, double ppq)
    {
        bpm = hostBpm > 0 ? hostBpm : static_cast<double> (params.tempo);
        following = hostPlaying;
        if (hostPlaying)
        {
            const double p = ppq * 4.0;
            if (! wasRunning || std::fabs (p - position) > 0.5) resync (p);
            position = p;
        }
    }

    void noteOn (int note, float velocity, int source = 0, long length = -1)
    {
        if (note < 0 || note > 127) return;
        Voice* v = nullptr;
        for (auto& c : voices) if (c.active && c.note == note && c.source == source) { c.held = false; c.sustained = false; c.release = relCoeff (0.03f); c.samplesLeft = -1; }
        for (auto& c : voices) if (! c.active) { v = &c; break; }
        if (v == nullptr) { v = &voices[0]; for (auto& c : voices) if (c.age < v->age) v = &c; }

        const float hz = 440.0f * std::pow (2.0f, static_cast<float> (note - 69) / 12.0f);
        const float seconds = std::clamp (4.0f * std::pow (0.5f, static_cast<float> (note - 48) / 30.0f), 0.8f, 6.0f);
        *v = {};
        v->active = v->held = true;
        v->note = note; v->source = source; v->vel = std::clamp (velocity, 0.0f, 1.0f);
        v->env = 1.0f; v->modEnv = 1.0f; v->tineEnv = 1.0f;
        v->inc = hz / sr;
        v->decay = std::exp (-1.0f / (seconds * 0.45f * sr));
        v->modDecay = std::exp (-1.0f / (0.35f * sr));
        v->tineDecay = std::exp (-1.0f / (0.09f * sr));
        v->release = relCoeff (0.09f);
        v->pan = std::clamp (static_cast<float> (note - 62) / 40.0f, -0.5f, 0.5f);
        v->samplesLeft = length;
        v->age = ++counter;
    }

    void noteOff (int note, int source = 0)
    {
        for (auto& v : voices)
            if (v.active && v.held && v.note == note && v.source == source)
            {
                v.held = false;
                if (pedal && source == 0) v.sustained = true;
            }
    }

    void setPedal (bool down)
    {
        pedal = down;
        if (! down) for (auto& v : voices) v.sustained = false;
    }

    // コードのカードを押したとき
    void playChord (int index)
    {
        const auto& c = progression().chords[index & 3];
        const long len = static_cast<long> (sr * 1.2f);
        noteOn (c.bass, 0.6f, 1, len);
        for (int n : c.notes) noteOn (n, 0.55f, 1, len);
    }

    void allSoundOff()
    {
        for (auto& v : voices) v = {};
        pedal = false; rimEnv = shakerEnv = kickEnv = 0;
        for (auto& b : chorusBuf) b = 0;
        for (auto& b : chorusBufR) b = 0;
        for (auto& ch : comb) for (auto& b : ch) std::fill (b.begin(), b.end(), 0.0f);
        for (auto& ch : ap) for (auto& b : ch) std::fill (b.begin(), b.end(), 0.0f);
    }

    int getStep() const { return lastStep >= 0 && running() ? static_cast<int> (lastStep % kPatternSteps) : -1; }
    int getBar() const  { return lastStep >= 0 && running() ? static_cast<int> ((lastStep / 16) % 4) : -1; }

    void render (float* left, float* right, int numSamples)
    {
        const bool run = running();
        if (run && ! wasRunning && ! following) { position = 0; lastStep = -1; }
        if (! run && wasRunning) releaseAuto();
        wasRunning = run;

        const double stepsPerSample = bpm * 4.0 / 60.0 / static_cast<double> (sr);
        const float volTarget = params.volume;
        const float combFb = 0.70f + 0.18f * params.room;

        for (int i = 0; i < numSamples; ++i)
        {
            if (run) { advanceSequencer (stepsPerSample); position += stepsPerSample; }

            float l = 0, r = 0;
            for (auto& v : voices)
            {
                if (! v.active) continue;
                if (v.samplesLeft > 0 && --v.samplesLeft == 0) v.held = false;
                v.attack = std::min (1.0f, v.attack + 1.0f / (0.004f * sr));
                v.env *= (v.held || v.sustained) ? v.decay : v.release;
                v.modEnv *= v.modDecay; v.tineEnv *= v.tineDecay;
                v.mod += v.inc; if (v.mod >= 1) v.mod -= 1;
                v.ph += v.inc;  if (v.ph >= 1) v.ph -= 1;
                v.tine += v.inc * 9.01f; v.tine -= std::floor (v.tine);
                const float index = (0.25f + 1.7f * v.vel * (0.5f + params.sparkle)) * (0.18f + 0.82f * v.modEnv);
                float s = std::sin (kTwoPi * v.ph + index * std::sin (kTwoPi * v.mod));
                if (v.inc * 9.01f < 0.45f) s += std::sin (kTwoPi * v.tine) * v.tineEnv * (0.05f + 0.3f * params.sparkle) * v.vel;
                s *= v.env * v.attack * (0.25f + 0.75f * v.vel) * 0.17f;
                l += s * (1.0f - v.pan); r += s * (1.0f + v.pan);
                if (v.env < 0.0003f) v.active = false;
            }

            // WATER: ゆれるコーラス + 左右に揺れるトレモロ
            lfo += 1.0f / sr; if (lfo > 1000.0f) lfo -= 1000.0f;
            const float w = params.water;
            const float trem = std::sin (kTwoPi * 3.1f * lfo) * 0.28f * w;
            chorusBuf[static_cast<size_t> (chorusPos)] = l;
            chorusBufR[static_cast<size_t> (chorusPos)] = r;
            const float dl = sr * (0.014f + 0.005f * w * std::sin (kTwoPi * 0.7f * lfo));
            const float dr = sr * (0.017f + 0.005f * w * std::sin (kTwoPi * 0.9f * lfo + 2.0f));
            l = (l + tap (chorusBuf, dl) * 0.8f * w) * (1.0f - trem);
            r = (r + tap (chorusBufR, dr) * 0.8f * w) * (1.0f + trem);
            if (++chorusPos >= static_cast<int> (chorusBuf.size())) chorusPos = 0;

            // リズム
            const float n = noise.next();
            float drums = 0, rimOut = 0;
            if (kickEnv > 0.0005f)
            {
                kickPhase += (48.0f + 60.0f * kickEnv * kickEnv) / sr; kickPhase -= std::floor (kickPhase);
                drums += std::sin (kTwoPi * kickPhase) * kickEnv * 0.32f;
                kickEnv *= std::exp (-1.0f / (0.09f * sr));
            }
            if (rimEnv > 0.0005f)
            {
                rimPhase += 1750.0f / sr; rimPhase -= std::floor (rimPhase);
                rimOut = (std::sin (kTwoPi * rimPhase) * 0.7f + n * 0.3f) * rimEnv * 0.2f;
                rimEnv *= std::exp (-1.0f / (0.014f * sr));
            }
            float sh = shakerLp.run (n); sh -= shakerHp.run (sh);
            sh *= shakerEnv * shakerRise * 0.3f;
            shakerRise = std::min (1.0f, shakerRise + 1.0f / (0.012f * sr));
            shakerEnv *= std::exp (-1.0f / (0.035f * sr));
            if (shakerEnv < 0.0001f) shakerEnv = 0;

            l += drums + rimOut * 0.8f + sh * 0.6f;
            r += drums + rimOut * 1.1f + sh;

            // ROOM: 部屋の響き(低いキックは通さない)
            float io[2] = { l, r };
            const float send[2] = { l - drums * 0.9f, r - drums * 0.9f };
            for (int ch = 0; ch < 2; ++ch)
            {
                float wet = 0;
                for (int k = 0; k < 4; ++k)
                {
                    auto& b = comb[ch][k]; int& p = combPos[ch][k];
                    const float y = b[static_cast<size_t> (p)];
                    b[static_cast<size_t> (p)] = send[ch] * 0.25f + combLp[ch][k].run (y) * combFb;
                    if (++p >= static_cast<int> (b.size())) p = 0;
                    wet += y;
                }
                for (int k = 0; k < 2; ++k)
                {
                    auto& b = ap[ch][k]; int& p = apPos[ch][k];
                    const float y = b[static_cast<size_t> (p)];
                    const float out = y - wet * 0.5f;
                    b[static_cast<size_t> (p)] = wet + y * 0.5f;
                    if (++p >= static_cast<int> (b.size())) p = 0;
                    wet = out;
                }
                float x = io[ch] + wet * params.room * 0.55f;
                // AIR: 高い音を持ち上げる/おさえる
                const float low = airLp[ch].run (x);
                x = low + (x - low) * (0.4f + 1.6f * params.air);
                io[ch] = x;
            }

            volumeNow += 0.002f * (volTarget - volumeNow);
            left[i]  = std::tanh (io[0] * volumeNow * 1.3f);
            right[i] = std::tanh (io[1] * volumeNow * 1.3f);
        }
    }

private:
    bool running() const { return following || params.play > 0.5f; }
    const Progression& progression() const { return kProgressions[std::clamp (static_cast<int> (params.progression + 0.5f), 0, kNumProgressions - 1)]; }
    float relCoeff (float seconds) const { return std::exp (-1.0f / (seconds * sr)); }

    double startOf (long step) const { return static_cast<double> (step) + ((step & 1) ? params.swing / 3.0 : 0.0); }
    long stepAt (double pos) const
    {
        long k = static_cast<long> (std::floor (pos));
        while (k >= 0 && startOf (k) > pos + 1.0e-9) --k;
        return k;
    }

    // DAW の再生開始位置が少しずれても、先頭の音を落とさない
    void resync (double p)
    {
        const long k = stepAt (p);
        lastStep = (k >= 0 && p - startOf (k) < 0.25) ? k - 1 : k;
        releaseAuto();
    }

    void releaseAuto() { for (auto& v : voices) if (v.source == 1) { v.held = false; v.samplesLeft = -1; } }

    static float level (char c) { return c == 'X' ? 1.0f : c == 'x' ? 0.75f : c == 'o' ? 0.4f : 0.0f; }

    void advanceSequencer (double stepsPerSample)
    {
        const long k = stepAt (position);
        if (k < 0 || k <= lastStep) return;
        lastStep = k;
        if (params.seqSound < 0.5f) return;

        const auto& rhythm = kRhythms[std::clamp (static_cast<int> (params.rhythm + 0.5f), 0, kNumRhythms - 1)];
        const int s = static_cast<int> (k % kPatternSteps);
        const auto& chord = progression().chords[(k / 16) % 4];

        auto lengthOf = [&] (const char* row)
        {
            int n = 1;
            while (n < 16 && row[(s + n) % kPatternSteps] == '.' && (s + n) % 16 != 0) ++n;
            return static_cast<long> (std::max (0.5, n - 0.35) / stepsPerSample);
        };

        if (params.keysOn > 0.5f)
        {
            if (const float v = level (rhythm.comp[s]); v > 0) for (int note : chord.notes) noteOn (note, v * 0.7f, 1, lengthOf (rhythm.comp));
            if (const float v = level (rhythm.bass[s]); v > 0) noteOn (s % 8 >= 4 ? chord.bass + 7 : chord.bass, v * 0.75f, 1, lengthOf (rhythm.bass));
        }
        if (params.percOn > 0.5f)
        {
            if (const float v = level (rhythm.rim[s]); v > 0)    { rimEnv = v; rimPhase = 0; }
            if (const float v = level (rhythm.shaker[s]); v > 0) { shakerEnv = v; shakerRise = 0.3f; }
            if (const float v = level (rhythm.kick[s]); v > 0)   { kickEnv = v; kickPhase = 0; }
        }
    }

    float tap (const std::vector<float>& b, float delay) const
    {
        const int size = static_cast<int> (b.size());
        float read = static_cast<float> (chorusPos) - delay;
        if (read < 0) read += static_cast<float> (size);
        const int i0 = static_cast<int> (read) % size;
        const float f = read - std::floor (read);
        return b[static_cast<size_t> (i0)] * (1 - f) + b[static_cast<size_t> ((i0 + 1) % size)] * f;
    }

    Params params;
    float sr = 48000.0f, volumeNow = 0.75f;
    std::array<Voice, kVoices> voices {};
    std::uint64_t counter = 0;
    bool pedal = false, following = false, wasRunning = false;
    double bpm = 118.0, position = 0;
    long lastStep = -1;
    Noise noise;
    float rimEnv = 0, rimPhase = 0, shakerEnv = 0, shakerRise = 1, kickEnv = 0, kickPhase = 0, lfo = 0;
    LowPass shakerLp, shakerHp, airLp[2], combLp[2][4];
    std::vector<float> chorusBuf, chorusBufR, comb[2][4], ap[2][2];
    int chorusPos = 0, combPos[2][4] {}, apPos[2][2] {};
};
} // namespace mnm
