// EDIT 画面: タイムライン、コードの編集、おしゃれコードの提案
#pragma once
#include "Ui.h"

class EditView final : public juce::Component
{
public:
    explicit EditView (MinamoProcessor&);
    void paint (juce::Graphics&) override;
    bool hitTest (int x, int y) override;   // 上のタブや下の再生バーは、後ろの画面に通す
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;

    void refresh();                 // 30回/秒: 外からの変化を取り込む
    void undo();

private:
    enum class Drag { none, move, stretchLeft, stretchRight, paint };

    void pushUndo (const mnm::Song&);
    void edit (const std::function<void (mnm::Song&)>&, bool audition = false);
    int snap() const;
    float stepWidth() const;
    int stepAt (float x) const;
    juce::Rectangle<float> blockRect (int) const;
    void deleteSelected();
    bool arpOn() const;
    void drawArp (juce::Graphics&, float y, bool on);

    MinamoProcessor& processor;
    mnm::Song song, atDragStart, lastSeen;
    std::vector<mnm::Song> history;
    std::vector<mnm::Idea> ideas;
    int selected = 0, seenVersion = 0, seenPart = 0, seenLoad = 0;
    bool confirmCopy = false;

    Drag drag = Drag::none;
    int dragBlock = -1, grabStep = 0, paintLane = 0, paintValue = 0;

    juce::ComboBox sig, bars, snapBox, rhythm, keyBox, arpBox;
    std::unique_ptr<juce::ComboBoxParameterAttachment> rhythmLink, keyLink, arpLink;
};
