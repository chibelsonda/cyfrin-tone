#include "apps/standalone/MacWindowZoom.h"

#import <AppKit/AppKit.h>

namespace cyfrin
{
bool isMacWindowZoomed(void* nativeView) noexcept
{
    return [[(__bridge NSView*) nativeView window] isZoomed];
}

void setMacWindowZoomed(void* nativeView, bool enabled)
{
    auto* window = [(__bridge NSView*) nativeView window];
    if (window != nil && [window isZoomed] != enabled)
        [window zoom:nil];
}
} // namespace cyfrin
