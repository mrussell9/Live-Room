#import <Cocoa/Cocoa.h>

// EMBED TRIAL: see PluginEmbedTrial.h. What only Cocoa can say or do, for the trial's test words.
// Cocoa must come first, and JUCE's namespace stays closed here, because both define Point/Component.
#define DONT_SET_USING_JUCE_NAMESPACE 1
#include <JuceHeader.h>

juce::Image captureNativeView (void* nsView);   // Snapshot.mm

juce::String embedTrialResponder (void* windowView, void* pluginView);
juce::String embedTrialWindows();
void embedTrialActivate (void* windowView);
void embedTrialKey (void* windowView, int keyCode, const juce::String& characters, bool command);
void embedTrialDrag (void* windowView, float x0, float y0, float x1, float y1, bool rightButton, int clicks);
juce::Image embedTrialWindowPicture (int index);
void* embedTrialWindowContent (int index);
int embedTrialZoom (void* pluginView, int naturalWidth, int naturalHeight, float scale, juce::String* found);
bool embedTrialScreenAccess();

bool embedTrialScreenAccess()
{
    return CGPreflightScreenCaptureAccess();   // (only asks whether; it puts no prompt on the screen)
}

/*  1: the frame was not the smaller size; 2: the view did not draw its natural size into it; 4: the plugin's own
    view inside was not at the corner. 0: nothing to put right. */
int embedTrialZoom (void* pluginView, int naturalWidth, int naturalHeight, float scale, juce::String* found)
{
    @autoreleasepool
    {
        NSView* view = (__bridge NSView*) pluginView;

        if (view == nil || naturalWidth <= 0 || naturalHeight <= 0)
            return 0;

        auto changed = 0;
        const auto wanted = NSMakeRect (0, 0, naturalWidth, naturalHeight);
        const auto frame = NSMakeSize (std::round (naturalWidth * scale), std::round (naturalHeight * scale));
        juce::String was;
        was << "frame " << view.frame.size.width << "x" << view.frame.size.height << " bounds " << view.bounds.origin.x << "," << view.bounds.origin.y
            << " " << view.bounds.size.width << "x" << view.bounds.size.height << " flipped " << (int) view.isFlipped;

        if (! NSEqualSizes (view.frame.size, frame))
        {
            [view setFrameSize: frame];
            changed |= 1;
        }

        // (read back, the bounds are the frame divided by the scale: equal only to a rounding error)
        const auto near = [] (CGFloat a, CGFloat b) { return std::abs (a - b) < 0.05; };

        if (! (near (view.bounds.origin.x, 0) && near (view.bounds.origin.y, 0) && near (view.bounds.size.width, wanted.size.width) && near (view.bounds.size.height, wanted.size.height)))
        {
            [view setBounds: wanted];
            changed |= 2;
        }

        // (the plugin's own view inside: at the corner, whatever the frame was when the plugin placed it)
        for (NSView* inside in view.subviews)
        {
            was << " | inside " << inside.frame.origin.x << "," << inside.frame.origin.y << " " << inside.frame.size.width << "x" << inside.frame.size.height
                << " mask " << (int) inside.autoresizingMask << " flipped " << (int) inside.isFlipped;

            if (! NSEqualPoints (inside.frame.origin, NSZeroPoint) && NSEqualSizes (inside.frame.size, wanted.size))
            {
                [inside setFrameOrigin: NSZeroPoint];
                changed |= 4;
            }
        }

        if (changed != 0 && found != nullptr)
            *found = was + " -> " + juce::String (changed);

        return changed;
    }
}

/*  Who has the keyboard in the window: the class of its first responder, and whether that is the plugin's view
    or something inside it. */
juce::String embedTrialResponder (void* windowView, void* pluginView)
{
    @autoreleasepool
    {
        NSView* view = (__bridge NSView*) windowView;
        NSView* plugin = (__bridge NSView*) pluginView;

        if (view == nil || view.window == nil)
            return "no window";

        NSResponder* first = view.window.firstResponder;
        juce::String text (first != nil ? NSStringFromClass ([first class]).UTF8String : "nobody");

        if (plugin != nil && [first isKindOfClass: [NSView class]] && [(NSView*) first isDescendantOf: plugin])
            text << " (inside the plugin's view)";
        else if (first == view)
            text << " (Live Room's own view)";

        text << (NSApp.isActive ? ", app in front" : ", app not in front") << (view.window.isKeyWindow ? ", window has the keys" : ", window does not have the keys");
        return text;
    }
}

juce::String embedTrialWindows()
{
    @autoreleasepool
    {
        juce::Array<juce::var> list;
        int index = 0;

        for (NSWindow* w in NSApp.windows)
        {
            auto* o = new juce::DynamicObject();
            o->setProperty ("index", index++);
            o->setProperty ("number", (int) w.windowNumber);
            o->setProperty ("class", juce::String (NSStringFromClass ([w class]).UTF8String));
            o->setProperty ("title", juce::String (w.title != nil ? w.title.UTF8String : ""));
            o->setProperty ("visible", (bool) w.isVisible);
            o->setProperty ("key", (bool) w.isKeyWindow);
            o->setProperty ("level", (int) w.level);
            o->setProperty ("x", (int) w.frame.origin.x); o->setProperty ("y", (int) w.frame.origin.y);
            o->setProperty ("w", (int) w.frame.size.width); o->setProperty ("h", (int) w.frame.size.height);
            o->setProperty ("child", w.parentWindow != nil);
            list.add (juce::var (o));
        }

        return juce::JSON::toString (juce::var (list));
    }
}

juce::Image embedTrialWindowPicture (int index)
{
    @autoreleasepool
    {
        NSArray<NSWindow*>* all = NSApp.windows;

        if (index < 0 || index >= (int) all.count)
            return {};

        NSView* content = all[(NSUInteger) index].contentView;
        return captureNativeView ((__bridge void*) (content.superview != nil ? content.superview : content));
    }
}

void* embedTrialWindowContent (int index)
{
    @autoreleasepool
    {
        NSArray<NSWindow*>* all = NSApp.windows;
        return index >= 0 && index < (int) all.count ? (__bridge void*) all[(NSUInteger) index].contentView : nullptr;
    }
}

void embedTrialActivate (void* windowView)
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

/*  A key down and, a moment later, up, put into the app's own event queue: it then takes the road a pressed key
    takes (the menus' keys, then the window, then whoever has the keyboard). */
void embedTrialKey (void* windowView, int keyCode, const juce::String& characters, bool command)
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

        [NSApp postEvent: make (NSEventTypeKeyDown) atStart: NO];

        dispatch_after (dispatch_time (DISPATCH_TIME_NOW, (int64_t) (0.06 * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{
            [NSApp postEvent: make (NSEventTypeKeyUp) atStart: NO];
        });
    }
}

/*  The pointer arriving, the button going down, the pointer moving in eight steps, the button coming up. The
    points are fractions of the window's view from its top left. As clickNativeView (Snapshot.mm) does, the
    events go straight to the view under the first point: a plugin's view when the point is in one. */
void embedTrialDrag (void* windowView, float x0, float y0, float x1, float y1, bool rightButton, int clicks)
{
    @autoreleasepool
    {
        NSView* view = (__bridge NSView*) windowView;

        if (view == nil || view.window == nil)
            return;

        NSWindow* window = view.window;
        const auto number = window.windowNumber;
        const auto size = view.bounds.size;

        auto point = [view, size] (float x, float y)
        {
            return [view convertPoint: NSMakePoint (size.width * x, size.height * (view.isFlipped ? y : 1.0f - y)) toView: nil];
        };

        const auto from = point (x0, y0), to = point (x1, y1);

        auto make = [number] (NSEventType type, NSPoint at, int clicks)
        {
            const auto down = type == NSEventTypeLeftMouseDown || type == NSEventTypeRightMouseDown || type == NSEventTypeLeftMouseDragged;
            return [NSEvent mouseEventWithType: type
                                      location: at
                                 modifierFlags: 0
                                     timestamp: [NSProcessInfo processInfo].systemUptime
                                  windowNumber: number
                                       context: nil
                                   eventNumber: 0
                                    clickCount: clicks
                                      pressure: down ? 1.0f : 0.0f];
        };

        NSView* frame = window.contentView.superview != nil ? window.contentView.superview : window.contentView;
        NSView* target = [frame hitTest: [frame convertPoint: from fromView: nil]];

        if (target == nil)
            return;

        if (window.level == NSNormalWindowLevel && window.canBecomeKeyWindow)   // (not a menu: asked to take the keys, it would close)
            [window makeKeyAndOrderFront: nil];

        [target mouseMoved: make (NSEventTypeMouseMoved, from, 0)];

        const auto moves = (std::abs (x0 - x1) < 1.0e-6f && std::abs (y0 - y1) < 1.0e-6f) ? 0 : 8;
        const auto step = 0.03;

        // (a double click: a whole click first, then the second press and release counted as the second)
        for (int c = 1; c <= clicks; ++c)
        {
            const auto base = 0.06 + 0.16 * (c - 1);
            const auto last = c == clicks;

            dispatch_after (dispatch_time (DISPATCH_TIME_NOW, (int64_t) (base * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{
                if (rightButton)   [target rightMouseDown: make (NSEventTypeRightMouseDown, from, c)];
                else               [target mouseDown: make (NSEventTypeLeftMouseDown, from, c)];
            });

            if (last)
                for (int i = 1; i <= moves; ++i)
                {
                    const auto at = NSMakePoint (from.x + (to.x - from.x) * i / moves, from.y + (to.y - from.y) * i / moves);

                    dispatch_after (dispatch_time (DISPATCH_TIME_NOW, (int64_t) ((base + 0.04 + step * i) * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{
                        [target mouseDragged: make (NSEventTypeLeftMouseDragged, at, 1)];
                    });
                }

            dispatch_after (dispatch_time (DISPATCH_TIME_NOW, (int64_t) ((base + 0.12 + (last ? step * moves : 0.0)) * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{
                const auto where = last ? to : from;

                if (rightButton)   [target rightMouseUp: make (NSEventTypeRightMouseUp, where, c)];
                else               [target mouseUp: make (NSEventTypeLeftMouseUp, where, c)];
            });
        }
    }
}
