#import <Cocoa/Cocoa.h>

// See PluginScreen.h. Cocoa must come first, and JUCE's namespace stays closed here, because both define Point/Component.

bool pluginScreenHasKeyboard (void* hostView);
void pluginScreenKeyboardTo (void* windowView);

bool pluginScreenHasKeyboard (void* hostView)
{
    @autoreleasepool
    {
        NSView* view = (__bridge NSView*) hostView;

        if (view == nil || view.window == nil)
            return false;

        NSResponder* first = view.window.firstResponder;

        // (a text field being typed into has the window's field editor as first responder: a view like any other)
        return [first isKindOfClass: [NSView class]] && [(NSView*) first isDescendantOf: view];
    }
}

void pluginScreenKeyboardTo (void* windowView)
{
    @autoreleasepool
    {
        NSView* view = (__bridge NSView*) windowView;

        if (view != nil && view.window != nil && view.window.firstResponder != view)
            [view.window makeFirstResponder: view];   // (not makeKeyWindow: another window the player is in stays in front)
    }
}

//==============================================================================
// For a test copy only (PluginScreen::test): what a person does with the keyboard, done through the app's own
// event queue, so that a key takes the road a pressed key takes.

#define DONT_SET_USING_JUCE_NAMESPACE 1
#include <JuceHeader.h>
#include <array>
#include <algorithm>

void pluginScreenTestActivate (void* windowView);
bool pluginScreenTestKeyboardInto (void* hostView, float xFraction, float yFraction);
void pluginScreenTestKey (void* windowView, int keyCode, const juce::String& characters, bool command);
juce::String pluginScreenTestResponder (void* windowView, void* hostView);

void pluginScreenTestActivate (void* windowView)
{
    @autoreleasepool
    {
        NSView* view = (__bridge NSView*) windowView;

        if (view == nil || view.window == nil)
            return;

        [NSApp activateIgnoringOtherApps: YES];
        [view.window makeKeyAndOrderFront: nil];
    }
}

/*  As a click on the plugin does: the view at that point of the host view (fractions from its top left), or the
    nearest one above it that takes the keyboard, becomes the window's first responder. False if none would. */
bool pluginScreenTestKeyboardInto (void* hostView, float xFraction, float yFraction)
{
    @autoreleasepool
    {
        NSView* host = (__bridge NSView*) hostView;

        if (host == nil || host.window == nil || host.superview == nil)
            return false;

        const auto size = host.bounds.size;
        const auto inHost = NSMakePoint (size.width * xFraction, size.height * (host.isFlipped ? yFraction : 1.0f - yFraction));

        // (walked down by hand: a JUCE view answers hitTest with itself, whatever lies in it)
        NSView* found = nil;
        NSView* at = host;

        for (bool deeper = true; deeper;)
        {
            deeper = false;

            for (NSView* child in at.subviews.reverseObjectEnumerator)
                if (! child.hidden && NSPointInRect ([at convertPoint: inHost fromView: host], child.frame))
                {
                    // (the deepest one: a JUCE plugin's view says it does not accept the keyboard, and takes it
                    //  itself when something in it is clicked that wants it)
                    at = found = child;
                    deeper = true;
                    break;
                }
        }

        return found != nil && [host.window makeFirstResponder: found];
    }
}

juce::String pluginScreenTestViews (void* hostView);

/*  The views inside the host view, for a test's report: class, frame, hidden, whether it takes the keyboard. */
juce::String pluginScreenTestViews (void* hostView)
{
    @autoreleasepool
    {
        juce::String out;
        std::function<void (NSView*, int)> walk = [&] (NSView* v, int depth)
        {
            if (v == nil || depth > 6)
                return;

            const auto f = v.frame;
            out << juce::String::repeatedString (" ", depth) << juce::String::fromUTF8 (NSStringFromClass ([v class]).UTF8String)
                << " " << (int) f.origin.x << "," << (int) f.origin.y << " " << (int) f.size.width << "x" << (int) f.size.height
                << (v.hidden ? " hidden" : "") << (v.flipped ? " flipped" : "") << (v.acceptsFirstResponder ? " keys" : "") << "; ";

            for (NSView* child in v.subviews)
                walk (child, depth + 1);
        };

        walk ((__bridge NSView*) hostView, 0);
        return out;
    }
}

void pluginScreenTestKey (void* windowView, int keyCode, const juce::String& characters, bool command)
{
    @autoreleasepool
    {
        NSView* view = (__bridge NSView*) windowView;

        if (view == nil || view.window == nil)
            return;

        const auto number = view.window.windowNumber;
        NSString* text = [NSString stringWithUTF8String: characters.toRawUTF8()];
        const NSEventModifierFlags flags = command ? NSEventModifierFlagCommand : 0;

        auto make = [number, text, flags, keyCode] (NSEventType type)
        {
            return [NSEvent keyEventWithType: type
                                    location: NSZeroPoint
                               modifierFlags: flags
                                   timestamp: [NSProcessInfo processInfo].systemUptime
                                windowNumber: number
                                     context: nil
                                  characters: text
                 charactersIgnoringModifiers: text
                                   isARepeat: NO
                                     keyCode: (unsigned short) keyCode];
        };

        // (both made now: this file is not compiled with ARC, and the block below keeps an event it names alive
        //  but not a string inside a C++ closure, which had gone by the time the key came up: a crash, 2026-12-10)
        NSEvent* down = make (NSEventTypeKeyDown);
        NSEvent* up = make (NSEventTypeKeyUp);

        [NSApp postEvent: down atStart: NO];

        dispatch_after (dispatch_time (DISPATCH_TIME_NOW, (int64_t) (0.06 * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{
            [NSApp postEvent: up atStart: NO];
        });
    }
}

/*  Who has the keyboard in that window: "live room" (the window's own view), "plugin" (something inside the host
    view), "host" (the host view itself), or the class of whatever else. With "key" before it when the window is
    the key window and the app is in front. */
/*  The main window's view as the system has it: how many views it holds directly, and how many of those are not
    hidden. Each plugin place puts one there (its host view): at most one of them may be in sight at a time. */
juce::String pluginScreenTestChildViews (void* windowView);

juce::String pluginScreenTestChildViews (void* windowView)
{
    @autoreleasepool
    {
        NSView* view = (__bridge NSView*) windowView;

        if (view == nil)
            return "no view";

        int all = 0, shown = 0;

        for (NSView* child in view.subviews)
        {
            ++all;
            shown += child.isHidden ? 0 : 1;
        }

        return juce::String (all) + " views, " + juce::String (shown) + " not hidden";
    }
}

juce::String pluginScreenTestResponder (void* windowView, void* hostView)
{
    @autoreleasepool
    {
        NSView* view = (__bridge NSView*) windowView;
        NSView* host = (__bridge NSView*) hostView;

        if (view == nil || view.window == nil)
            return "no window";

        NSResponder* first = view.window.firstResponder;
        juce::String who = first == view ? "live room"
                         : first == host && host != nil ? "host"
                         : ([first isKindOfClass: [NSView class]] && host != nil && [(NSView*) first isDescendantOf: host]) ? "plugin"
                         : juce::String ([NSStringFromClass ([first class]) UTF8String]);

        return (view.window.isKeyWindow && NSApp.isActive ? "key, " : "not key, ") + who;
    }
}

//==============================================================================
/*  A part of a view as it is drawn now (x, y, w, h in the view's points from its top left), as a picture at the
    screen's own pixels. As captureNativeView (Snapshot.mm) but without the PNG there and back, which costs a sixth
    to half a second for a plugin's view: this is taken every time a plugin's view leaves the window.

    The picture is a juce::Image in plain memory (SoftwareImageType), on purpose. Copied into JUCE's own image type
    for the Mac (the default), the same pixels came back plain white about half the time: measured 2026-12-10 on
    three Neural DSP plugins, 61 of 126 white with the default type and 0 of 126 in plain memory, the bitmap
    itself being right and unchanging every time. (Not the plugin, not the moment and not the way the bitmap was
    read: each of those was tried first.)

    Empty if the view drew nothing but one flat colour: no picture is better than a blank one. */
juce::Image pluginScreenPicture (void* nsView, int x, int y, int w, int h);

juce::Image pluginScreenPicture (void* nsView, int x, int y, int w, int h)
{
    @autoreleasepool
    {
        NSView* view = (__bridge NSView*) nsView;

        if (view == nil || w < 1 || h < 1)
            return {};

        const auto full = view.bounds;

        if (full.size.width < 1 || full.size.height < 1)
            return {};

        NSBitmapImageRep* rep = [view bitmapImageRepForCachingDisplayInRect: full];

        if (rep == nil)
            return {};

        [view cacheDisplayInRect: full toBitmapImageRep: rep];

        const auto wide = (int) rep.pixelsWide, high = (int) rep.pixelsHigh;
        const auto* data = rep.bitmapData;

        if (data == nullptr || wide < 1 || high < 1 || rep.bitsPerPixel != 32 || rep.isPlanar)
            return {};

        // (the picture's rows run from the top, as the points asked for do)
        const auto scale = (double) wide / full.size.width;
        const auto left = juce::jlimit (0, wide, juce::roundToInt (x * scale)), top = juce::jlimit (0, high, juce::roundToInt (y * scale));
        const auto right = juce::jlimit (left, wide, juce::roundToInt ((x + w) * scale)), bottom = juce::jlimit (top, high, juce::roundToInt ((y + h) * scale));
        const auto partWide = right - left, partHigh = bottom - top;

        if (partWide < 1 || partHigh < 1)
            return {};

        const auto alphaFirst = (rep.bitmapFormat & NSBitmapFormatAlphaFirst) != 0;   // (a plugin's view is opaque: the alpha is left out)
        const auto stride = (int) rep.bytesPerRow;
        auto pixel = [&] (int column, int row)   { return data + (size_t) (top + row) * (size_t) stride + (size_t) (left + column) * 4 + (alphaFirst ? 1 : 0); };

        // one flat colour? (looked for on a grid of the part)
        const auto* reference = pixel (partWide / 2, partHigh / 2);
        auto flat = true;

        for (int i = 1; i < 20 && flat; ++i)
            for (int k = 1; k < 20 && flat; ++k)
                flat = memcmp (pixel (partWide * i / 20, partHigh * k / 20), reference, 3) == 0;

        if (flat)
            return {};

        juce::Image image (juce::Image::RGB, partWide, partHigh, false, juce::SoftwareImageType());
        juce::Image::BitmapData out (image, juce::Image::BitmapData::writeOnly);

        for (int row = 0; row < partHigh; ++row)
        {
            const auto* in = pixel (0, row);
            auto* to = out.getLinePointer (row);

            for (int column = 0; column < partWide; ++column, in += 4, to += out.pixelStride)
                ((juce::PixelRGB*) to)->setARGB (255, in[0], in[1], in[2]);
        }

        return image;
    }
}

//==============================================================================
/*  Whether the display is asleep: nothing is drawn then, and a picture asked of a view comes back blank. */
bool pluginScreenDisplayAsleep();

bool pluginScreenDisplayAsleep()
{
    return CGDisplayIsAsleep (CGMainDisplayID()) != 0;
}
