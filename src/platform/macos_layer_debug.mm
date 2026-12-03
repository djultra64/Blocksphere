// Optional macOS diagnostics: logs the window, view and CAMetalLayer geometry
// whenever it changes, when TETRISPHERE_DEBUG_LAYER is set. Main thread only.
#import <AppKit/AppKit.h>
#import <QuartzCore/CAMetalLayer.h>

#include <cstdio>
#include <cstdlib>
#include <string>

namespace tetrisphere {

void log_macos_metal_layer(void* metal_view) {
    static const bool enabled = std::getenv("TETRISPHERE_DEBUG_LAYER") != nullptr;
    if (!enabled || metal_view == nullptr) return;
    static std::string last;
    NSView* view = (__bridge NSView*)metal_view;
    NSWindow* window = view.window;
    CAMetalLayer* layer = (CAMetalLayer*)view.layer;
    char line[1024];
    std::snprintf(line, sizeof line,
        "{\"event\":\"macos_layer\",\"fullscreen\":%d,"
        "\"window\":\"%.0fx%.0f\",\"content\":\"%.0fx%.0f\","
        "\"view\":\"%.0f,%.0f %.0fx%.0f\",\"autoresize\":%lu,"
        "\"layer\":\"%.0f,%.0f %.0fx%.0f\",\"scale\":%.1f,\"gravity\":\"%s\","
        "\"drawable\":\"%.0fx%.0f\",\"opaque\":%d,\"backing\":%.1f}",
        window != nil && (window.styleMask & NSWindowStyleMaskFullScreen) != 0,
        window.frame.size.width, window.frame.size.height,
        window.contentView.frame.size.width, window.contentView.frame.size.height,
        view.frame.origin.x, view.frame.origin.y, view.frame.size.width, view.frame.size.height,
        (unsigned long)view.autoresizingMask,
        layer.frame.origin.x, layer.frame.origin.y, layer.bounds.size.width, layer.bounds.size.height,
        layer.contentsScale, layer.contentsGravity.UTF8String,
        layer.drawableSize.width, layer.drawableSize.height,
        layer.opaque ? 1 : 0, window.backingScaleFactor);
    if (last != line) {
        last = line;
        std::fprintf(stdout, "%s\n", line);
        std::fflush(stdout);
    }
}

} // namespace tetrisphere
