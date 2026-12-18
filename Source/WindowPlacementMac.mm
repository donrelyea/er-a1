#include "WindowPlacementNative.h"

#if JUCE_MAC

#import <Cocoa/Cocoa.h>

namespace era {
namespace {

float globalScale()
{
    return juce::jmax (0.001f, juce::Desktop::getInstance().getGlobalScaleFactor());
}

CGFloat primaryScreenHeight()
{
    NSArray* screens = [NSScreen screens];
    if ([screens count] == 0)
        return 0.0;
    // Index 0 is the display that owns the menu bar. NSScreen.mainScreen is not.
    return [[screens objectAtIndex: 0] frame].size.height;
}

juce::Rectangle<int> cocoaToLogical (NSRect frame)
{
    const float scale = globalScale();
    const float x = static_cast<float> (frame.origin.x) / scale;
    const float y = static_cast<float> (primaryScreenHeight() - (frame.origin.y + frame.size.height)) / scale;
    const float w = static_cast<float> (frame.size.width) / scale;
    const float h = static_cast<float> (frame.size.height) / scale;
    return { juce::roundToInt (x), juce::roundToInt (y), juce::roundToInt (w), juce::roundToInt (h) };
}

NSRect logicalToCocoa (juce::Rectangle<int> logical)
{
    const float scale = globalScale();
    NSRect cocoa;
    cocoa.size.width = static_cast<CGFloat> (logical.getWidth()) * scale;
    cocoa.size.height = static_cast<CGFloat> (logical.getHeight()) * scale;
    cocoa.origin.x = static_cast<CGFloat> (logical.getX()) * scale;
    cocoa.origin.y = primaryScreenHeight() - (static_cast<CGFloat> (logical.getY()) * scale + cocoa.size.height);
    return cocoa;
}

NSWindow* windowFor (const juce::Component& component)
{
    auto* peer = component.getPeer();
    if (peer == nullptr)
        return nil;

    id handle = static_cast<id> (peer->getNativeHandle());
    if (handle == nil || ! [handle isKindOfClass: [NSView class]])
        return nil;

    return [(NSView*) handle window];
}

} // namespace

NativeWindowFrame queryTopLevelWindow (const juce::Component& component)
{
    NativeWindowFrame result;
    JUCE_AUTORELEASEPOOL
    {
        NSWindow* window = windowFor (component);
        if (window == nil)
            return result;

        result.bounds = cocoaToLogical ([window frame]);
        result.found = ! result.bounds.isEmpty();
        result.zoomed = ([window styleMask] & NSWindowStyleMaskFullScreen) != 0;
        // inLiveResize is set only while the user is dragging a resize edge.
        // The burst is short, so this does not track a later, intentional resize.
        result.adjustable = result.found
                            && ! result.zoomed
                            && ! [window isMiniaturized]
                            && ! [window inLiveResize];
    }
    return result;
}

bool placeTopLevelWindow (const juce::Component& component, juce::Rectangle<int> frame)
{
    if (frame.isEmpty())
        return false;

    JUCE_AUTORELEASEPOOL
    {
        NSWindow* window = windowFor (component);
        if (window == nil || [window isMiniaturized])
            return false;
        if (([window styleMask] & NSWindowStyleMaskFullScreen) != 0)
            return false;

        [window setFrame: logicalToCocoa (frame) display: YES animate: NO];
        return true;
    }
}

} // namespace era

#endif
