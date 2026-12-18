#pragma once

#include <algorithm>
#include <cmath>

namespace era {

// Screen space is top-left origin, y grows downward, in logical pixels.
struct ScreenRect {
    int x = 0;
    int y = 0;
    int w = 0;
    int h = 0;

    constexpr bool empty() const noexcept { return w <= 0 || h <= 0; }
    constexpr int right() const noexcept { return x + w; }
    constexpr int bottom() const noexcept { return y + h; }
    constexpr bool operator== (const ScreenRect& other) const noexcept
    {
        return x == other.x && y == other.y && w == other.w && h == other.h;
    }
    constexpr bool operator!= (const ScreenRect& other) const noexcept { return ! (*this == other); }
};

struct FitWindowRequest {
    ScreenRect frame;
    ScreenRect content;
    int minContentW = 1;
    int minContentH = 1;
    int maxContentW = 100000;
    int maxContentH = 100000;
    // Width / height. 0 keeps the content's current aspect.
    double contentAspect = 0;
    const ScreenRect* workAreas = nullptr;
    int workAreaCount = 0;
    int primaryIndex = 0;
    // Title-bar intersection narrower than this (or the bar, if it is narrower) is not grabbable.
    int grabWidth = 64;
};

struct FitWindowResult {
    ScreenRect frame;
    ScreenRect content;
    bool moved = false;
    bool resized = false;
    bool relaxedMinimum = false;
};

struct FitSizeRequest {
    int width = 0;
    int height = 0;
    int minWidth = 1;
    int minHeight = 1;
    int maxWidth = 100000;
    int maxHeight = 100000;
    int chromeTop = 0;
    int chromeLeft = 0;
    int chromeRight = 0;
    int chromeBottom = 0;
    double aspect = 0;
    const ScreenRect* workAreas = nullptr;
    int workAreaCount = 0;
    int primaryIndex = 0;
};

struct FitSizeResult {
    int width = 0;
    int height = 0;
    bool resized = false;
    bool relaxedMinimum = false;
};

inline ScreenRect intersectionOf (ScreenRect a, ScreenRect b) noexcept
{
    const int x1 = std::max (a.x, b.x);
    const int y1 = std::max (a.y, b.y);
    const int x2 = std::min (a.right(), b.right());
    const int y2 = std::min (a.bottom(), b.bottom());
    if (x2 <= x1 || y2 <= y1)
        return {};
    return { x1, y1, x2 - x1, y2 - y1 };
}

inline long long areaOf (ScreenRect rect) noexcept
{
    if (rect.empty())
        return 0;
    return static_cast<long long> (rect.w) * static_cast<long long> (rect.h);
}

namespace window_fit_detail {

struct FittedContent {
    int w = 1;
    int h = 1;
    bool relaxed = false;
    bool changed = false;
};

inline FittedContent fitContent (int w, int h, int availW, int availH,
                                 int minW, int minH, int maxW, int maxH, double aspect) noexcept
{
    const int capW = std::max (1, maxW);
    const int capH = std::max (1, maxH);
    const int limitW = std::max (1, std::min (std::max (1, availW), capW));
    const int limitH = std::max (1, std::min (std::max (1, availH), capH));

    const int curW = std::max (1, w);
    const int curH = std::max (1, h);
    if (aspect <= 0.0)
        aspect = static_cast<double> (curW) / static_cast<double> (curH);

    if (curW <= limitW && curH <= limitH)
        return { curW, curH, false, curW != w || curH != h };

    int nextW = limitW;
    int nextH = static_cast<int> (std::lround (static_cast<double> (nextW) / aspect));
    if (nextH > limitH)
    {
        nextH = limitH;
        nextW = static_cast<int> (std::lround (static_cast<double> (nextH) * aspect));
    }
    nextW = std::clamp (nextW, 1, limitW);
    nextH = std::clamp (nextH, 1, limitH);

    bool relaxed = false;
    const bool minFits = minW >= 1 && minH >= 1 && minW <= limitW && minH <= limitH;
    if (nextW < minW || nextH < minH)
    {
        if (minFits)
        {
            nextW = minW;
            nextH = minH;
        }
        else
        {
            relaxed = true;
        }
    }

    return { nextW, nextH, relaxed, nextW != w || nextH != h };
}

inline bool prefers (int candidate, int incumbent, int primary) noexcept
{
    if (candidate == primary && incumbent != primary)
        return true;
    if (incumbent == primary && candidate != primary)
        return false;
    return candidate < incumbent;
}

inline int indexWithLargestIntersection (ScreenRect probe, const ScreenRect* areas, int count, int primary) noexcept
{
    int best = -1;
    long long bestArea = -1;
    for (int i = 0; i < count; ++i)
    {
        if (areas[i].empty())
            continue;
        const long long overlap = areaOf (intersectionOf (probe, areas[i]));
        if (best < 0 || overlap > bestArea || (overlap == bestArea && overlap > 0 && prefers (i, best, primary)))
        {
            best = i;
            bestArea = overlap;
        }
    }
    return best < 0 ? std::clamp (primary, 0, std::max (0, count - 1)) : best;
}

inline long long distanceSquared (int px, int py, ScreenRect area) noexcept
{
    long long dx = 0;
    if (px < area.x)
        dx = static_cast<long long> (area.x) - px;
    else if (px > area.right())
        dx = static_cast<long long> (px) - area.right();

    long long dy = 0;
    if (py < area.y)
        dy = static_cast<long long> (area.y) - py;
    else if (py > area.bottom())
        dy = static_cast<long long> (py) - area.bottom();

    return dx * dx + dy * dy;
}

inline int nearestArea (ScreenRect frame, const ScreenRect* areas, int count, int primary) noexcept
{
    int best = -1;
    long long bestDist = 0;
    const int cx = frame.x + frame.w / 2;
    const int cy = frame.y + frame.h / 2;
    for (int i = 0; i < count; ++i)
    {
        if (areas[i].empty())
            continue;
        const long long dist = distanceSquared (cx, cy, areas[i]);
        if (best < 0 || dist < bestDist || (dist == bestDist && prefers (i, best, primary)))
        {
            best = i;
            bestDist = dist;
        }
    }
    return best < 0 ? std::clamp (primary, 0, std::max (0, count - 1)) : best;
}

inline bool titleBarReachable (ScreenRect title, const ScreenRect* areas, int count, int grabWidth) noexcept
{
    const int needW = std::min (title.w, std::max (1, grabWidth));
    const int needH = std::max (1, title.h);
    for (int i = 0; i < count; ++i)
    {
        const auto hit = intersectionOf (title, areas[i]);
        // One pixel of slack absorbs logical-to-physical rounding.
        if (hit.w >= needW && hit.h + 1 >= needH)
            return true;
    }
    return false;
}

inline void translateInto (ScreenRect& frame, ScreenRect area) noexcept
{
    int dx = 0;
    int dy = 0;
    if (frame.right() > area.right())
        dx = area.right() - frame.right();
    if (frame.x + dx < area.x)
        dx = area.x - frame.x;
    if (frame.bottom() > area.bottom())
        dy = area.bottom() - frame.bottom();
    if (frame.y + dy < area.y)
        dy = area.y - frame.y;
    frame.x += dx;
    frame.y += dy;
}

inline int usableAreaCount (const ScreenRect* areas, int count) noexcept
{
    int usable = 0;
    for (int i = 0; i < count; ++i)
        if (! areas[i].empty())
            ++usable;
    return usable;
}

} // namespace window_fit_detail

// Move a window fully onto a work area when its title bar is not grabbable on any
// connected display, and shrink it (keeping aspect, then the caller's minimum) so the
// frame fits that display. A window whose title bar is already grabbable keeps its
// position; it is resized only when it is larger than that display.
inline FitWindowResult fitWindowToWorkAreas (const FitWindowRequest& request) noexcept
{
    FitWindowResult result;
    result.frame = request.frame;
    result.content = request.content;

    if (request.workAreas == nullptr || window_fit_detail::usableAreaCount (request.workAreas, request.workAreaCount) == 0)
        return result;
    if (request.frame.empty() || request.content.empty())
        return result;

    const int primary = std::clamp (request.primaryIndex, 0, request.workAreaCount - 1);
    const int chromeLeft = std::max (0, request.content.x - request.frame.x);
    const int chromeTop = std::max (0, request.content.y - request.frame.y);
    const int chromeRight = std::max (0, request.frame.right() - request.content.right());
    const int chromeBottom = std::max (0, request.frame.bottom() - request.content.bottom());

    const int titleH = chromeTop >= 8 ? chromeTop : std::min (request.frame.h, 22);
    const ScreenRect title { request.frame.x, request.frame.y, request.frame.w,
                             std::max (1, std::min (titleH, request.frame.h)) };

    const bool reachable = window_fit_detail::titleBarReachable (title, request.workAreas, request.workAreaCount, request.grabWidth);

    int target = 0;
    if (reachable)
    {
        target = window_fit_detail::indexWithLargestIntersection (title, request.workAreas, request.workAreaCount, primary);
    }
    else
    {
        const int peeked = window_fit_detail::indexWithLargestIntersection (request.frame, request.workAreas, request.workAreaCount, primary);
        const bool anyOverlap = peeked >= 0 && areaOf (intersectionOf (request.frame, request.workAreas[peeked])) > 0;
        target = anyOverlap ? peeked
                            : window_fit_detail::nearestArea (request.frame, request.workAreas, request.workAreaCount, primary);
    }

    const ScreenRect area = request.workAreas[target];
    if (area.empty())
        return result;

    const auto fitted = window_fit_detail::fitContent (request.content.w, request.content.h,
                                                       area.w - chromeLeft - chromeRight,
                                                       area.h - chromeTop - chromeBottom,
                                                       request.minContentW, request.minContentH,
                                                       request.maxContentW, request.maxContentH,
                                                       request.contentAspect);

    ScreenRect frame { request.frame.x, request.frame.y,
                       fitted.w + chromeLeft + chromeRight,
                       fitted.h + chromeTop + chromeBottom };

    // A grabbable window stays where the host or the user put it. Shift only when the
    // title bar cannot be grabbed, or when shrinking would otherwise leave the fitted
    // window hanging off the display it belongs to.
    if (! reachable || fitted.changed)
        window_fit_detail::translateInto (frame, area);

    result.frame = frame;
    result.content = { frame.x + chromeLeft, frame.y + chromeTop, fitted.w, fitted.h };
    result.moved = result.frame.x != request.frame.x || result.frame.y != request.frame.y;
    result.resized = fitted.changed || result.frame.w != request.frame.w || result.frame.h != request.frame.h;
    result.relaxedMinimum = fitted.relaxed;
    return result;
}

// Used before a top-level window exists. Keeps the design size when any connected
// display can show it, otherwise fits it to the display that can show the most.
inline FitSizeResult fitContentToWorkAreas (const FitSizeRequest& request) noexcept
{
    FitSizeResult result { std::max (0, request.width), std::max (0, request.height), false, false };
    if (request.workAreas == nullptr || window_fit_detail::usableAreaCount (request.workAreas, request.workAreaCount) == 0)
        return result;
    if (request.width <= 0 || request.height <= 0)
        return result;

    const int primary = std::clamp (request.primaryIndex, 0, request.workAreaCount - 1);
    const int chromeW = std::max (0, request.chromeLeft) + std::max (0, request.chromeRight);
    const int chromeH = std::max (0, request.chromeTop) + std::max (0, request.chromeBottom);

    bool anyFits = false;
    for (int i = 0; i < request.workAreaCount; ++i)
    {
        const auto& area = request.workAreas[i];
        if (area.empty())
            continue;
        if (request.width + chromeW <= area.w && request.height + chromeH <= area.h)
            anyFits = true;
    }

    if (anyFits)
    {
        const auto fitted = window_fit_detail::fitContent (request.width, request.height,
                                                           request.width, request.height,
                                                           request.minWidth, request.minHeight,
                                                           request.maxWidth, request.maxHeight,
                                                           request.aspect);
        result.width = fitted.w;
        result.height = fitted.h;
        result.resized = fitted.changed;
        result.relaxedMinimum = fitted.relaxed;
        return result;
    }

    window_fit_detail::FittedContent best;
    long long bestArea = -1;
    int bestIndex = -1;
    for (int i = 0; i < request.workAreaCount; ++i)
    {
        const auto& area = request.workAreas[i];
        if (area.empty())
            continue;
        const auto fitted = window_fit_detail::fitContent (request.width, request.height,
                                                           area.w - chromeW, area.h - chromeH,
                                                           request.minWidth, request.minHeight,
                                                           request.maxWidth, request.maxHeight,
                                                           request.aspect);
        const long long fittedArea = static_cast<long long> (fitted.w) * static_cast<long long> (fitted.h);
        if (bestIndex < 0 || fittedArea > bestArea
            || (fittedArea == bestArea && window_fit_detail::prefers (i, bestIndex, primary)))
        {
            best = fitted;
            bestArea = fittedArea;
            bestIndex = i;
        }
    }

    if (bestIndex < 0)
        return result;

    result.width = best.w;
    result.height = best.h;
    result.resized = best.w != request.width || best.h != request.height;
    result.relaxedMinimum = best.relaxed;
    return result;
}

} // namespace era
