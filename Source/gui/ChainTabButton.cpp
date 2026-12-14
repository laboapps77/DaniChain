#include "ChainTabButton.h"

namespace
{
const juce::Colour tabBackground { 0xff0d1117 };
const juce::Colour tabOutline { 0xff252b35 };
const juce::Colour accentColour { 0xff6ee7f9 };
const juce::Colour textColour { 0xff9aa6b6 };
}

ChainTabButton::ChainTabButton (juce::String tabIdToUse, juce::String displayText)
    : tabId (std::move (tabIdToUse)),
      labelText (std::move (displayText))
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void ChainTabButton::setActive (bool shouldBeActive)
{
    if (active == shouldBeActive)
        return;

    active = shouldBeActive;
    repaint();
}

void ChainTabButton::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat().reduced (0.5f);

    auto background = active ? accentColour.withAlpha (0.20f) : tabBackground;

    if (dropHighlight)
        background = accentColour.withAlpha (0.30f);

    g.setColour (background);
    g.fillRoundedRectangle (bounds, 6.0f);

    g.setColour (active || dropHighlight ? accentColour : tabOutline);
    g.drawRoundedRectangle (bounds, 6.0f, 1.0f);

    g.setColour (active ? juce::Colours::white : textColour);
    g.setFont (juce::Font (juce::FontOptions (12.0f, juce::Font::bold)));
    g.drawText (labelText, getLocalBounds(), juce::Justification::centred, false);
}

void ChainTabButton::mouseDown (const juce::MouseEvent&)
{
    mouseDownInside = true;
    dragging = false;
}

void ChainTabButton::mouseDrag (const juce::MouseEvent& event)
{
    if (dragging || event.getDistanceFromDragStart() < 6)
        return;

    if (auto* container = juce::DragAndDropContainer::findParentDragContainerFor (this))
    {
        dragging = true;
        mouseDownInside = false;
        container->startDragging (tabId, this);
    }
}

void ChainTabButton::mouseUp (const juce::MouseEvent&)
{
    const auto wasClick = mouseDownInside && ! dragging;

    mouseDownInside = false;
    dragging = false;

    if (wasClick && onClick != nullptr)
        onClick();
}

bool ChainTabButton::isInterestedInDragSource (const SourceDetails& details)
{
    return details.description.toString() != tabId;
}

void ChainTabButton::itemDragEnter (const SourceDetails&)
{
    dropHighlight = true;
    repaint();
}

void ChainTabButton::itemDragExit (const SourceDetails&)
{
    dropHighlight = false;
    repaint();
}

void ChainTabButton::itemDropped (const SourceDetails& details)
{
    dropHighlight = false;
    repaint();

    if (onTabDropped != nullptr)
        onTabDropped (details.description.toString());
}
