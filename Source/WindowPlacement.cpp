#include "WindowPlacement.h"

#include "WindowFit.h"
#include "WindowPlacementNative.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <cstdlib>
#include <vector>

namespace era {
namespace {

struct DisplayList {
    std::vector<ScreenRect> areas;
    int primary = 0;
};

DisplayList currentWorkAreas()
{
    DisplayList list;
    const auto& displays = juce::Desktop::getInstance().getDisplays();
    for (int i = 0; i < displays.displays.size(); ++i)
    {
        const auto& display = displays.displays.getReference (i);
        const auto area = display.userBounds.toNearestInt();
        if (area.isEmpty())
            continue;
        if (display.isMain)
            list.primary = static_cast<int> (list.areas.size());
        list.areas.push_back ({ area.getX(), area.getY(), area.getWidth(), area.getHeight() });
    }
    return list;
}

ScreenRect toScreen (juce::Rectangle<int> rect)
{
    return { rect.getX(), rect.getY(), rect.getWidth(), rect.getHeight() };
}

juce::Rectangle<int> fromScreen (ScreenRect rect)
{
    return { rect.x, rect.y, rect.w, rect.h };
}

bool differs (ScreenRect a, ScreenRect b)
{
    return std::abs (a.x - b.x) > 2 || std::abs (a.y - b.y) > 2
           || std::abs (a.w - b.w) > 2 || std::abs (a.h - b.h) > 2;
}

// Host main windows are far larger than the editor. A floating plugin window or the
// standalone frame tracks the editor, plus a title bar and a thin border.
bool isFloatingEditorWindow (juce::Rectangle<int> content, juce::Rectangle<int> frame)
{
    if (content.isEmpty() || frame.isEmpty())
        return false;
    if (! frame.expanded (8).contains (content))
        return false;

    const int slackW = frame.getWidth() - content.getWidth();
    const int slackH = frame.getHeight() - content.getHeight();
    if (slackW <= 180 && slackH <= 260)
        return true;

    const auto contentArea = static_cast<long long> (content.getWidth()) * content.getHeight();
    const auto frameArea = static_cast<long long> (frame.getWidth()) * frame.getHeight();
    return frameArea > 0 && contentArea * 100 >= frameArea * 55;
}

void relaxMinimum (juce::Component& editor, EditorSizeLimits& limits, int width, int height)
{
    if (width >= limits.minW && height >= limits.minH)
        return;

    limits.minW = std::clamp (std::min (limits.minW, width), 1, std::max (1, limits.maxW));
    limits.minH = std::clamp (std::min (limits.minH, height), 1, std::max (1, limits.maxH));
    if (auto* processorEditor = dynamic_cast<juce::AudioProcessorEditor*> (&editor))
        if (auto* constrainer = processorEditor->getConstrainer())
            constrainer->setSizeLimits (limits.minW, limits.minH, limits.maxW, limits.maxH);
}

} // namespace

void fitEditorSizeToDisplays (juce::Component& editor, EditorSizeLimits& limits)
{
    const auto displays = currentWorkAreas();
    if (displays.areas.empty() || editor.getWidth() <= 0 || editor.getHeight() <= 0)
        return;

    FitSizeRequest request;
    request.width = editor.getWidth();
    request.height = editor.getHeight();
    request.minWidth = limits.minW;
    request.minHeight = limits.minH;
    request.maxWidth = limits.maxW;
    request.maxHeight = limits.maxH;
    // Reserve a title bar so the first size the host copies already clears the menu bar.
    // Side borders are measured for real once the native window exists.
    request.chromeTop = 32;
    request.aspect = static_cast<double> (request.width) / static_cast<double> (request.height);
    request.workAreas = displays.areas.data();
    request.workAreaCount = static_cast<int> (displays.areas.size());
    request.primaryIndex = displays.primary;

    const auto fitted = fitContentToWorkAreas (request);
    if (! fitted.resized)
        return;

    relaxMinimum (editor, limits, fitted.width, fitted.height);
    editor.setSize (fitted.width, fitted.height);
}

void recoverEditorWindow (juce::Component& editor, EditorSizeLimits& limits)
{
    if (editor.getPeer() == nullptr || ! editor.isShowing())
        return;

    const auto native = queryTopLevelWindow (editor);
    if (! native.found || native.zoomed || ! native.adjustable)
        return;

    const auto contentBounds = editor.getScreenBounds();
    if (! isFloatingEditorWindow (contentBounds, native.bounds))
        return;

    const auto displays = currentWorkAreas();
    if (displays.areas.empty())
        return;

    const auto content = toScreen (contentBounds);
    const auto frame = toScreen (native.bounds);

    FitWindowRequest request;
    request.frame = frame;
    request.content = content;
    request.minContentW = limits.minW;
    request.minContentH = limits.minH;
    request.maxContentW = limits.maxW;
    request.maxContentH = limits.maxH;
    request.contentAspect = content.h > 0 ? static_cast<double> (content.w) / static_cast<double> (content.h) : 0.0;
    request.workAreas = displays.areas.data();
    request.workAreaCount = static_cast<int> (displays.areas.size());
    request.primaryIndex = displays.primary;

    const auto fitted = fitWindowToWorkAreas (request);
    const bool sizeChanged = differs ({ 0, 0, content.w, content.h }, { 0, 0, fitted.content.w, fitted.content.h });
    const bool frameChanged = differs (frame, fitted.frame);
    if (! sizeChanged && ! frameChanged)
        return;

    if (fitted.relaxedMinimum || fitted.content.w < limits.minW || fitted.content.h < limits.minH)
        relaxMinimum (editor, limits, fitted.content.w, fitted.content.h);

    // Resize before moving. Hosts often reapply the saved origin when the view size
    // changes, and the later one-shot check (or the move just below) puts it back.
    if (sizeChanged)
        editor.setSize (fitted.content.w, fitted.content.h);

    if (frameChanged)
        placeTopLevelWindow (editor, fromScreen (fitted.frame));
}

} // namespace era
