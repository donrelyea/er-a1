#include "WindowPlacementNative.h"

#if JUCE_WINDOWS

#ifndef NOMINMAX
 #define NOMINMAX
#endif
#include <windows.h>

namespace era {
namespace {

HWND rootWindow (const juce::Component& component)
{
    auto* peer = component.getPeer();
    if (peer == nullptr)
        return nullptr;

    auto hwnd = static_cast<HWND> (peer->getNativeHandle());
    if (hwnd == nullptr)
        return nullptr;

    if (auto* root = GetAncestor (hwnd, GA_ROOT))
        return root;

    return hwnd;
}

juce::Rectangle<int> physicalToLogicalRect (juce::Rectangle<int> physical)
{
    const auto& displays = juce::Desktop::getInstance().getDisplays();
    return displays.physicalToLogical (physical).toNearestInt();
}

juce::Rectangle<int> logicalToPhysicalRect (juce::Rectangle<int> logical)
{
    const auto& displays = juce::Desktop::getInstance().getDisplays();
    const auto* display = displays.getDisplayForRect (logical, false);
    return displays.logicalToPhysical (logical, display).toNearestInt();
}

} // namespace

NativeWindowFrame queryTopLevelWindow (const juce::Component& component)
{
    NativeWindowFrame result;
    const HWND root = rootWindow (component);
    if (root == nullptr)
        return result;

    RECT rect {};
    if (! GetWindowRect (root, &rect))
        return result;

    const int width = static_cast<int> (rect.right - rect.left);
    const int height = static_cast<int> (rect.bottom - rect.top);
    if (width <= 0 || height <= 0)
        return result;

    // A minimized window reports a sentinel rectangle around (-32000, -32000).
    if (rect.left <= -32000 && rect.top <= -32000)
        return result;

    result.bounds = physicalToLogicalRect ({ rect.left, rect.top, width, height });
    result.found = ! result.bounds.isEmpty();
    result.zoomed = IsZoomed (root) != FALSE;
    const bool minimized = IsIconic (root) != FALSE;
    result.adjustable = result.found && ! result.zoomed && ! minimized;
    return result;
}

bool placeTopLevelWindow (const juce::Component& component, juce::Rectangle<int> frame)
{
    if (frame.isEmpty())
        return false;

    const HWND root = rootWindow (component);
    if (root == nullptr || IsIconic (root))
        return false;

    if (IsZoomed (root))
        ShowWindow (root, SW_SHOWNORMAL);

    const auto physical = logicalToPhysicalRect (frame);
    const BOOL ok = SetWindowPos (root,
                                  nullptr,
                                  physical.getX(),
                                  physical.getY(),
                                  physical.getWidth(),
                                  physical.getHeight(),
                                  SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
    return ok != FALSE;
}

} // namespace era

#endif
