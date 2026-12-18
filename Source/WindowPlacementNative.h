#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace era {

struct NativeWindowFrame {
    juce::Rectangle<int> bounds;
    bool found = false;
    bool adjustable = false;
    bool zoomed = false;
};

// Frame of the top-level native window that contains this component, in JUCE
// logical screen coordinates (top-left origin, y downward).
NativeWindowFrame queryTopLevelWindow (const juce::Component& component);

bool placeTopLevelWindow (const juce::Component& component, juce::Rectangle<int> frame);

#if ! JUCE_MAC && ! JUCE_WINDOWS

inline NativeWindowFrame queryTopLevelWindow (const juce::Component&)
{
    return {};
}

inline bool placeTopLevelWindow (const juce::Component&, juce::Rectangle<int>)
{
    return false;
}

#endif

} // namespace era
