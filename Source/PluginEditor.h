// 画面
#pragma once
#include "EditView.h"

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
    void setEditing (bool);
    int chordPage (const mnm::Song&) const;
    int noteAt (juce::Point<int>) const;

    MinamoProcessor& processor;
    juce::Image background;
    juce::ComboBox chords, rhythm, keyBox;
    std::unique_ptr<juce::ComboBoxParameterAttachment> chordsLink, rhythmLink, keyLink;
    std::array<juce::Slider, 7> knobs;               // 絵は自分で描くので、透明にして操作だけ受け持つ
    std::array<std::unique_ptr<juce::SliderParameterAttachment>, 7> knobLinks;
    EditView editView;
    bool editing = false, draggingMidi = false;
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
