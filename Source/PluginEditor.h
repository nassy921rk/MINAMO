// 画面
#pragma once
#include "EditView.h"
#include "MixView.h"

// 960 x 640 の大きさで描き、ウィンドウに合わせて全体を拡大・縮小する
class MinamoView final : public juce::Component, private juce::Timer
{
public:
    explicit MinamoView (MinamoProcessor&);
    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    void timerCallback() override;
    bool learnClick (int target, const juce::MouseEvent&);
    juce::String mappingText (int target) const;
    void releaseKey();
    void setScreen (int);                   // 0=PLAY 1=EDIT 2=MIX
    int chordPage (const mnm::Song&) const;
    int noteAt (juce::Point<int>) const;

    MinamoProcessor& processor;
    juce::Image background;
    juce::ComboBox chords, rhythm, keyBox, arpBox, rateBox, rangeBox;
    std::unique_ptr<juce::ComboBoxParameterAttachment> chordsLink, rhythmLink, keyLink, arpLink, rateLink, rangeLink;
    std::array<juce::Slider, 8> knobs;               // 絵は自分で描くので、透明にして操作だけ受け持つ
    std::array<std::unique_ptr<juce::SliderParameterAttachment>, 8> knobLinks;
    EditView editView;
    MixView mixView;
    juce::ComboBox formBox;
    std::unique_ptr<juce::ComboBoxParameterAttachment> formLink;
    int screen = 0;
    bool draggingMidi = false;
    int page = 0;
    bool learning = false;
    int heldKey = -1;
    float dragStartTempo = 0;
    bool draggingTempo = false;
};

class MinamoEditor final : public juce::AudioProcessorEditor
{
public:
    explicit MinamoEditor (MinamoProcessor&);
    ~MinamoEditor() override;
    void resized() override;

private:
    std::unique_ptr<juce::LookAndFeel_V4> look;
    std::unique_ptr<MinamoView> view;
};
