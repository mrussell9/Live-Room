#import <Cocoa/Cocoa.h>
#import <CoreImage/CoreImage.h>

// Cocoa must come first, and JUCE's namespace stays closed here, because both define Point/Component.
#define DONT_SET_USING_JUCE_NAMESPACE 1
#include <JuceHeader.h>

juce::Image captureNativeView (void* nsView);

/*  Renders a native view hierarchy (e.g. a plugin editor window's content) into a JUCE image.
    Plugins that draw with Metal/OpenGL may come back blank; callers check for that.
*/
juce::Image captureNativeView (void* nsView)
{
    @autoreleasepool
    {
        NSView* view = (__bridge NSView*) nsView;

        if (view == nil || view.bounds.size.width < 1 || view.bounds.size.height < 1)
            return {};

        NSBitmapImageRep* rep = [view bitmapImageRepForCachingDisplayInRect: view.bounds];

        if (rep == nil)
            return {};

        [view cacheDisplayInRect: view.bounds toBitmapImageRep: rep];

        NSData* png = [rep representationUsingType: NSBitmapImageFileTypePNG properties: @{}];

        if (png == nil)
            return {};

        return juce::ImageFileFormat::loadFrom (png.bytes, (size_t) png.length);
    }
}

void clickNativeView (void* nsView, float xFraction, float yFraction);

/*  Clicks once inside a native view, at a position given as a fraction of its width and height
    (measured from the top left). Used by the developer aids to switch pages in a plugin's window.
*/
void clickNativeView (void* nsView, float xFraction, float yFraction)
{
    @autoreleasepool
    {
        NSView* view = (__bridge NSView*) nsView;

        if (view == nil || view.window == nil)
            return;

        const auto size = view.bounds.size;
        const auto local = NSMakePoint (size.width * xFraction, size.height * (view.isFlipped ? yFraction : 1.0f - yFraction));
        const auto inWindow = [view convertPoint: local toView: nil];

        NSWindow* window = view.window;
        const auto number = window.windowNumber;

        // A real click is the pointer arriving, the button going down, and a moment later coming up; plugin
        // windows ignore a press that has none of the lead-up, or that is released in the same instant.
        auto make = [inWindow, number] (NSEventType type, int clicks)
        {
            return [NSEvent mouseEventWithType: type
                                      location: inWindow
                                 modifierFlags: 0
                                     timestamp: [NSProcessInfo processInfo].systemUptime
                                  windowNumber: number
                                       context: nil
                                   eventNumber: 0
                                    clickCount: clicks
                                      pressure: type == NSEventTypeLeftMouseDown ? 1.0f : 0.0f];
        };

        // The press goes straight to whichever view is under that point (the plugin's own), rather than
        // through the window, which would swallow a click that arrives while another app is in front.
        NSView* frame = window.contentView.superview != nil ? window.contentView.superview : window.contentView;
        NSView* target = [frame hitTest: [frame convertPoint: inWindow fromView: nil]];

        if (target == nil)
            return;

        [window makeKeyAndOrderFront: nil];
        [target mouseMoved: make (NSEventTypeMouseMoved, 0)];

        dispatch_after (dispatch_time (DISPATCH_TIME_NOW, (int64_t) (0.06 * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{
            [target mouseDown: make (NSEventTypeLeftMouseDown, 1)];

            dispatch_after (dispatch_time (DISPATCH_TIME_NOW, (int64_t) (0.12 * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{
                [target mouseUp: make (NSEventTypeLeftMouseUp, 1)];
            });
        });
    }
}

juce::Image makeQrCode (const juce::String& text);

/*  Makes a QR code with the system's own generator: black squares on white, one pixel per square. */
juce::Image makeQrCode (const juce::String& text)
{
    @autoreleasepool
    {
        CIFilter* filter = [CIFilter filterWithName: @"CIQRCodeGenerator"];

        if (filter == nil)
            return {};

        NSData* message = [NSData dataWithBytes: text.toRawUTF8() length: text.getNumBytesAsUTF8()];
        [filter setValue: message forKey: @"inputMessage"];
        [filter setValue: @"M" forKey: @"inputCorrectionLevel"];

        CIImage* code = filter.outputImage;

        if (code == nil)
            return {};

        NSBitmapImageRep* rep = [[NSBitmapImageRep alloc] initWithCIImage: code];
        NSData* png = [rep representationUsingType: NSBitmapImageFileTypePNG properties: @{}];

        if (png == nil)
            return {};

        return juce::ImageFileFormat::loadFrom (png.bytes, (size_t) png.length);
    }
}

bool systemReducesMotion();

/** The Mac's Accessibility > Display > Reduce motion (Design/03-stage.md P11: no crossfades, no tag highlight). */
bool systemReducesMotion()
{
    return [[NSWorkspace sharedWorkspace] accessibilityDisplayShouldReduceMotion];
}
