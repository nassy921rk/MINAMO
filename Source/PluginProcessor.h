// DAW とやりとりする部分
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "dsp/Engine.h"
#include "MidiMap.h"

class MinamoProcessor final : public juce::AudioProcessor, private juce::AsyncUpdater
{
public:
    MinamoProcessor();
    ~MinamoProcessor() override { cancelPendingUpdate(); }

    void prepareToPlay (double sampleRate, int) override;
    void releaseResources() override {}
    void reset() override { engine.allSoundOff(); }
    bool isBusesLayoutSupported (const BusesLayout& l) const override { return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo(); }
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "MINAMO"; }
    bool acceptsMidi() const override  { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    float value (int param) const { return raw[(size_t) param]->load (std::memory_order_relaxed); }
    void setValue (int param, float v);          // 画面から値を変える(DAW にも伝わる)

    void playChordFromUi (int index) { if (index >= 0 && index < 32) uiChords.fetch_or (1u << index); }

    // 曲(コードの帯とリズム)。画面と音の両方が使うので、写しを受け渡す
    mnm::Song getSong();
    void setSong (const mnm::Song&);
    int getSongVersion() const { return songVersion.load(); }
    juce::File exportMidi (const juce::File& folder);     // MIDI ドラッグ用
    void setLearnTarget (int t) { learnTarget = t; }
    int getLearnTarget() const { return learnTarget.load(); }
    MidiMap& getMidiMap() { return *midiMap; }

    juce::AudioProcessorValueTreeState state;
    juce::MidiKeyboardState keyboardState;       // 画面の鍵盤
    std::atomic<double> hostTempo { 0.0 };
    std::atomic<bool> hostPlaying { false };
    std::atomic<int> shownStep { -1 };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void updateParams();
    void handleMidi (const juce::MidiMessage&);
    void handleAsyncUpdate() override;
    void syncPresets();   // 一覧(進行・リズム)が変わっていたら読み込む。songLock を持って呼ぶ
    mnm::Params currentParams() const;

    juce::CriticalSection songLock;
    mnm::Song song = mnm::Song::initial();
    std::atomic<int> songVersion { 1 };
    int engineVersion = 0;

    mnm::Engine engine;
    std::array<std::atomic<float>*, mnm::kNumParams> raw {};
    std::array<juce::RangedAudioParameter*, mnm::kNumParams> parameters {};
    juce::SharedResourcePointer<MidiMap> midiMap;
    std::atomic<int> learnTarget { -1 }, playToggles { 0 };
    std::atomic<unsigned> uiChords { 0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MinamoProcessor)
};
