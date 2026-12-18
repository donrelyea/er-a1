#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace era {

struct EditorSizeLimits {
    int minW = 1;
    int minH = 1;
    int maxW = 100000;
    int maxH = 100000;
};

// Shrink the editor when every connected display is smaller than the design size.
// A multi-monitor setup keeps the design size when any display can show it.
void fitEditorSizeToDisplays (juce::Component& editor, EditorSizeLimits& limits);

// If the top-level host or standalone window is off-screen, or its title bar is not
// grabbable on a connected display, move it onto the nearest visible work area.
// Shrink it when that display is smaller than the window. No-ops while the user is
// dragging, and does nothing when the editor is embedded in a much larger host window.
void recoverEditorWindow (juce::Component& editor, EditorSizeLimits& limits);

} // namespace era
