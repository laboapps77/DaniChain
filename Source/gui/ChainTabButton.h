#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

// A tab that can be dragged onto another tab to move its module to the front
// of the processing chain. The editor owns the drag-and-drop container.
class ChainTabButton final : public juce::Component,
                             public juce::DragAndDropTarget
{
public:
    ChainTabButton (juce::String tabIdToUse, juce::String displayText);

    std::function<void()> onClick;
    std::function<void (const juce::String& draggedTabId)> onTabDropped;

    void setActive (bool shouldBeActive);

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& event) override;
    void mouseDrag (const juce::MouseEvent& event) override;
    void mouseUp (const juce::MouseEvent& event) override;

    bool isInterestedInDragSource (const SourceDetails& details) override;
    void itemDragEnter (const SourceDetails& details) override;
    void itemDragExit (const SourceDetails& details) override;
    void itemDropped (const SourceDetails& details) override;

    const juce::String& getTabId() const noexcept { return tabId; }

private:
    juce::String tabId;
    juce::String labelText;
    bool active = false;
    bool dragging = false;
    bool mouseDownInside = false;
    bool dropHighlight = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChainTabButton)
};
