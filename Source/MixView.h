// MIX 画面: 楽器ごとの音量と音色、A/B の構成、自分の曲の保存
#pragma once
#include "Ui.h"

class MixView final : public juce::Component, private juce::ListBoxModel
{
public:
    explicit MixView (MinamoProcessor&);
    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    bool hitTest (int x, int y) override;   // 上のタブや下の再生バーは、後ろの画面に通す
    void mouseDown (const juce::MouseEvent&) override;

    void refresh();          // 30回/秒
    void leave();            // ほかの画面へ移るとき
    void reloadList();

private:
    int getNumRows() override { return names.size(); }
    void paintListBoxItem (int row, juce::Graphics&, int w, int h, bool selected) override;
    void selectedRowsChanged (int row) override;
    void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override;

    void save();
    void load();
    void remove();
    void say (const juce::String& s) { status = s; repaint(); }
    void setLearning (bool);

    MinamoProcessor& processor;
    std::array<juce::ComboBox, 6> sounds;
    std::array<std::unique_ptr<juce::ComboBoxParameterAttachment>, 6> soundLinks;
    std::array<juce::Slider, 6> volumes;
    std::array<std::unique_ptr<juce::SliderParameterAttachment>, 6> volumeLinks;
    juce::ComboBox form;
    std::unique_ptr<juce::ComboBoxParameterAttachment> formLink;
    juce::TextEditor nameBox;
    juce::ListBox list;
    juce::StringArray names;
    juce::String status, confirmSave, confirmDelete;
    bool learning = false, confirmCopy = false;
};
