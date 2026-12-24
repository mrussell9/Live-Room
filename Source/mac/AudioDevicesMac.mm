#import <AVFoundation/AVFoundation.h>
#import <AppKit/AppKit.h>
#import <CoreAudio/CoreAudio.h>

// The system's headers come first, and JUCE's namespace stays closed here, because both define Point/Component.
#define DONT_SET_USING_JUCE_NAMESPACE 1
#include "../Platform.h"

/*  The Mac's answer to "may Live Room hear the inputs" (docs/first-run-plan.md B1) and the way to the page where that
    is switched on (Design/11-first-run.md U2). Objective-C++ because only AVFoundation says the first.

    What the Mac does, as far as it was established (docs/first-run-plan.md, G10's notes): the system asks its question
    the first time a program starts an audio device with inputs, which for Live Room is in Engine's constructor
    (deviceManager.initialise), before its window exists. The answer read here is the same one the audio system goes
    by: until it is "allowed", every input arrives as silence. Nothing here asks the question or changes the answer.

    And what kind of thing a listed audio device is (Engine::listedDevices), which only the Mac's audio system knows.
    Here and not in PlatformMac.cpp because the system's audio headers and JUCE's open namespace both have a Point
    and an AudioBuffer.
*/
namespace platform
{
MicrophoneAccess systemMicrophoneAccess()
{
    @autoreleasepool
    {
        switch ([AVCaptureDevice authorizationStatusForMediaType: AVMediaTypeAudio])
        {
            case AVAuthorizationStatusAuthorized:     return MicrophoneAccess::allowed;
            case AVAuthorizationStatusDenied:         return MicrophoneAccess::refused;
            case AVAuthorizationStatusRestricted:     return MicrophoneAccess::refused;   // (the Mac's owner may not change it)
            case AVAuthorizationStatusNotDetermined:  return MicrophoneAccess::notAsked;
        }

        return MicrophoneAccess::unknown;
    }
}

// (the address every macOS since 10.14 opens at Privacy > Microphone; System Settings, from macOS 13, takes it too)
bool openMicrophoneSettings()
{
    @autoreleasepool
    {
        NSURL* page = [NSURL URLWithString: @"x-apple.systempreferences:com.apple.preference.security?Privacy_Microphone"];
        return page != nil && [[NSWorkspace sharedWorkspace] openURL: page];
    }
}

// What the Mac's audio system says a device is joined by ("transport"). Asked of every device it lists until one has
// that name, the name JUCE lists it by (the device's own, kAudioDevicePropertyDeviceNameCFString). Two devices of one
// name get a number from JUCE ("UMC1820 (2)") and are not found here: unknown, and the name decides. Only reads.
AudioDeviceKind audioDeviceKind (const juce::String& deviceName)
{
    const AudioObjectPropertyAddress all { kAudioHardwarePropertyDevices, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain };
    UInt32 bytes = 0;

    if (deviceName.isEmpty() || AudioObjectGetPropertyDataSize (kAudioObjectSystemObject, &all, 0, nullptr, &bytes) != noErr || bytes == 0)
        return AudioDeviceKind::unknown;

    std::vector<AudioObjectID> devices (bytes / sizeof (AudioObjectID));

    if (AudioObjectGetPropertyData (kAudioObjectSystemObject, &all, 0, nullptr, &bytes, devices.data()) != noErr)
        return AudioDeviceKind::unknown;

    devices.resize (juce::jmin (devices.size(), (size_t) bytes / sizeof (AudioObjectID)));

    for (const auto device : devices)
    {
        const AudioObjectPropertyAddress named { kAudioDevicePropertyDeviceNameCFString, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain };
        CFStringRef name = nullptr;
        UInt32 size = sizeof (name);

        if (AudioObjectGetPropertyData (device, &named, 0, nullptr, &size, &name) != noErr || name == nullptr)
            continue;

        const auto same = juce::String::fromCFString (name) == deviceName;
        CFRelease (name);

        if (! same)
            continue;

        const AudioObjectPropertyAddress joinedBy { kAudioDevicePropertyTransportType, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain };
        UInt32 transport = 0;
        size = sizeof (transport);

        if (AudioObjectGetPropertyData (device, &joinedBy, 0, nullptr, &size, &transport) != noErr)
            return AudioDeviceKind::unknown;

        switch (transport)
        {
            case kAudioDeviceTransportTypeBuiltIn:        return AudioDeviceKind::builtIn;
            case kAudioDeviceTransportTypeUSB:
            case kAudioDeviceTransportTypeFireWire:
            case kAudioDeviceTransportTypeThunderbolt:
            case kAudioDeviceTransportTypePCI:
            case kAudioDeviceTransportTypeAVB:            return AudioDeviceKind::wired;
            case kAudioDeviceTransportTypeBluetooth:
            case kAudioDeviceTransportTypeBluetoothLE:
            case kAudioDeviceTransportTypeAirPlay:        return AudioDeviceKind::wireless;
            case kAudioDeviceTransportTypeHDMI:
            case kAudioDeviceTransportTypeDisplayPort:    return AudioDeviceKind::screen;
            case kAudioDeviceTransportTypeVirtual:        return AudioDeviceKind::software;
            default:                                      return AudioDeviceKind::unknown;   // (an aggregate the band made itself, a phone used as a microphone, anything newer)
        }
    }

    return AudioDeviceKind::unknown;
}
} // namespace platform
