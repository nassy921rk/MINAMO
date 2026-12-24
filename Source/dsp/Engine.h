// 音を作る部分(JUCE を使わないので、単体でテストできます)
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>
#include "../Params.h"
#include "Sequence.h"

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

// 1音ぶん
struct Voice
{
    int inst = 0, wait = 0, period = 2, pos = 0;   // wait: 鳴り始めるまでの待ち(ギターのジャラーン用)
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
    static constexpr int kVoices = 48;

    void prepare (double sampleRate)
    {
        sr = static_cast<float> (sampleRate);
        for (auto& s : strings) s.assign (static_cast<size_t> (sr / 25.0f) + 4, 0.0f);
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

    void noteOn (int note, float velocity, int source = 0, long length = -1, int inst = kEPiano, int delay = 0)
    {
        if (note < 0 || note > 127 || inst < 0 || inst >= kNumInstruments) return;
        Voice* v = nullptr;
        for (auto& c : voices) if (c.active && c.note == note && c.source == source && c.inst == inst) { c.held = false; c.sustained = false; c.release = relCoeff (0.03f); c.samplesLeft = -1; c.wait = 0; }
        for (auto& c : voices) if (! c.active) { v = &c; break; }
        if (v == nullptr) { v = &voices[0]; for (auto& c : voices) if (c.age < v->age) v = &c; }

        const float hz = 440.0f * std::pow (2.0f, static_cast<float> (note - 69) / 12.0f);
        const float seconds = std::clamp (4.0f * std::pow (0.5f, static_cast<float> (note - 48) / 30.0f), 0.8f, 6.0f);
        *v = {};
        v->active = v->held = true;
        v->inst = inst; v->wait = delay;
        v->note = note; v->source = source; v->vel = std::clamp (velocity, 0.0f, 1.0f);
        v->env = 1.0f; v->modEnv = 1.0f; v->tineEnv = 1.0f;
        v->inc = hz / sr;
        float decaySec = seconds * 0.45f, modSec = 0.35f, tineSec = 0.09f, relSec = 0.09f;
        if (inst == kVibes)   { decaySec = seconds * 0.7f; tineSec = 0.25f; relSec = 0.25f; }
        if (inst == kMarimba) { decaySec = std::clamp (seconds * 0.09f, 0.12f, 0.5f); tineSec = 0.03f; relSec = 0.15f; }
        if (inst == kGuitar)  { decaySec = seconds * 0.5f; relSec = 0.07f; }
        if (inst == kBass)    { decaySec = 0.9f; modSec = 0.12f; relSec = 0.05f; }
        v->decay = relCoeff (decaySec);
        v->modDecay = relCoeff (modSec);
        v->tineDecay = relCoeff (tineSec);
        v->release = relCoeff (relSec);
        v->pan = std::clamp (static_cast<float> (note - 62) / 40.0f, -0.5f, 0.5f);
        if (inst == kBass) v->pan = 0;
        if (inst == kGuitar)
        {
            // 弦: 短いノイズを、音の高さの長さでぐるぐる回す(Karplus-Strong 方式)
            auto& s = strings[static_cast<size_t> (v - voices.data())];
            const float length2 = std::clamp (sr / hz - 0.5f, 2.0f, static_cast<float> (s.size() - 2));
            v->period = static_cast<int> (length2);
            v->mod = length2 - static_cast<float> (v->period);     // 端数(音程の補正)
            float low = 0;
            for (int i = 0; i <= v->period; ++i) { low += 0.45f * (noise.next() - low); s[static_cast<size_t> (i)] = low; }
        }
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

    void setSong (const Song& newSong) { song = newSong; }

    // コードのカードを押したとき
    void playChord (int index)
    {
        if (index < 0 || index >= song.count) return;
        playChord (song.blocks[static_cast<size_t> (index)].chord);
    }

    void playChord (const ChordData& c)
    {
        const long len = static_cast<long> (sr * 1.2f);
        const int inst = keySound();
        noteOn (c.bass, 0.6f, 1, len, params.bassOn > 0.5f ? static_cast<int> (kBass) : inst);
        std::array<int, kMaxNotes> notes {};
        const int n = c.voicing (notes);
        for (int i = 0; i < n; ++i) noteOn (notes[static_cast<size_t> (i)], 0.55f, 1, len, inst, inst == kGuitar ? static_cast<int> (sr * 0.012f) * i : 0);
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

    int keySound() const { return std::clamp (static_cast<int> (params.keySound + 0.5f), 0, kNumInstruments - 1); }
    int getStep() const { return lastStep >= 0 && running() ? static_cast<int> (lastStep % song.totalSteps()) : -1; }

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
                if (v.wait > 0) { --v.wait; continue; }
                if (v.samplesLeft > 0 && --v.samplesLeft == 0) v.held = false;
                v.attack = std::min (1.0f, v.attack + 1.0f / ((v.inst == kBass ? 0.008f : 0.003f) * sr));
                v.env *= (v.held || v.sustained) ? v.decay : v.release;
                v.modEnv *= v.modDecay; v.tineEnv *= v.tineDecay;
                v.ph += v.inc;  if (v.ph >= 1) v.ph -= 1;
                float s = 0, gain = 0.17f;
                if (v.inst == kEPiano)        // 丸い胴の音 + 短い「チン」
                {
                    v.mod += v.inc; if (v.mod >= 1) v.mod -= 1;
                    v.tine += v.inc * 9.01f; v.tine -= std::floor (v.tine);
                    const float index = (0.25f + 1.7f * v.vel * (0.5f + params.sparkle)) * (0.18f + 0.82f * v.modEnv);
                    s = std::sin (kTwoPi * v.ph + index * std::sin (kTwoPi * v.mod));
                    if (v.inc * 9.01f < 0.45f) s += std::sin (kTwoPi * v.tine) * v.tineEnv * (0.05f + 0.3f * params.sparkle) * v.vel;
                }
                else if (v.inst == kVibes)    // 鉄の板 + ゆれる音量
                {
                    v.tine += v.inc * 4.0f; v.tine -= std::floor (v.tine);
                    v.mod += 5.2f / sr; if (v.mod >= 1) v.mod -= 1;
                    s = std::sin (kTwoPi * v.ph);
                    if (v.inc * 4.0f < 0.45f) s += std::sin (kTwoPi * v.tine) * (0.08f + 0.35f * v.tineEnv) * (0.4f + params.sparkle);
                    s *= 1.0f - 0.3f * (0.5f + 0.5f * std::sin (kTwoPi * v.mod));
                    gain = 0.13f;
                }
                else if (v.inst == kMarimba)  // 木の板: 短くて丸い
                {
                    v.tine += v.inc * 3.93f; v.tine -= std::floor (v.tine);
                    s = std::sin (kTwoPi * v.ph);
                    if (v.inc * 3.93f < 0.45f) s += std::sin (kTwoPi * v.tine) * v.tineEnv * (0.3f + 0.5f * params.sparkle);
                    gain = 0.2f;
                }
                else if (v.inst == kGuitar)
                {
                    auto& b = strings[static_cast<size_t> (&v - voices.data())];
                    const int len = v.period + 1;
                    const float now = b[static_cast<size_t> (v.pos)];
                    const float next = b[static_cast<size_t> ((v.pos + 1) % len)];
                    s = now + (next - now) * (1.0f - v.mod);
                    b[static_cast<size_t> (v.pos)] = (now * 0.5f + next * 0.5f) * 0.996f;
                    v.pos = (v.pos + 1) % len;
                    gain = 0.42f;
                }
                else                          // ベース: 丸くて短い
                {
                    s = std::sin (kTwoPi * v.ph) + std::sin (2.0f * kTwoPi * v.ph) * (0.15f + 0.45f * v.modEnv);
                    s = std::tanh (s * 1.3f);
                    gain = 0.2f;
                }
                s *= v.env * v.attack * (0.25f + 0.75f * v.vel) * gain;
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

    void advanceSequencer (double stepsPerSample)
    {
        const long k = stepAt (position);
        if (k < 0 || k <= lastStep) return;
        lastStep = k;
        if (params.seqSound < 0.5f) return;

        const float human = params.human;
        eventsAt (song, params, static_cast<int> (k % song.totalSteps()), [&] (const Event& e)
        {
            const float jitter = 0.5f + 0.5f * noise.next();
            const float vel = std::clamp (e.vel * (1.0f + noise.next() * 0.25f * human), 0.05f, 1.0f);
            const int delay = static_cast<int> (e.delay / stepsPerSample + jitter * 0.018f * human * sr);
            if (e.inst == kDrum)          { rimEnv = vel; rimPhase = 0; }
            else if (e.inst == kDrum + 1) { shakerEnv = vel; shakerRise = 0.3f; }
            else if (e.inst == kDrum + 2) { kickEnv = vel; kickPhase = 0; }
            else noteOn (e.note, vel, 1, static_cast<long> (e.length / stepsPerSample), e.inst, delay);
        });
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
    Song song = Song::initial();
    std::array<std::vector<float>, kVoices> strings;
    float rimEnv = 0, rimPhase = 0, shakerEnv = 0, shakerRise = 1, kickEnv = 0, kickPhase = 0, lfo = 0;
    LowPass shakerLp, shakerHp, airLp[2], combLp[2][4];
    std::vector<float> chorusBuf, chorusBufR, comb[2][4], ap[2][2];
    int chorusPos = 0, combPos[2][4] {}, apPos[2][2] {};
};
} // namespace mnm
