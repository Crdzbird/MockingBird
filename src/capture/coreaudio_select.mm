// Binds the capture unit to the chosen microphone, or to the system default:
// a preferred AVAudioSession input on iOS, a device on the unit on macOS.
#include "capture/coreaudio_backend.hpp"

#if defined(__APPLE__)

#include "capture/coreaudio_impl.hpp"

#if TARGET_OS_IPHONE
#import <AVFoundation/AVFoundation.h>
#else
#include <CoreAudio/AudioHardware.h>
#endif

namespace mockingbird {
OSStatus coreaudio_select_input(AudioComponentInstance unit, const std::string& device_id,
                                AudioUnitElement element) {
#if TARGET_OS_IPHONE
    (void)unit;
    (void)element;
    AVAudioSession* session = [AVAudioSession sharedInstance];
    if (device_id.empty()) {
        [session setPreferredInput:nil error:nil];
        return noErr;
    }
    NSString* wanted = [NSString stringWithUTF8String:device_id.c_str()];
    for (AVAudioSessionPortDescription* port in session.availableInputs) {
        if ([port.UID isEqualToString:wanted]) {
            return [session setPreferredInput:port error:nil] ? noErr : kAudioUnitErr_InvalidProperty;
        }
    }
    return kAudioUnitErr_InvalidProperty;
#else
    AudioDeviceID device = kAudioObjectUnknown;
    UInt32 size = sizeof(device);
    if (device_id.empty()) {
        AudioObjectPropertyAddress addr = {kAudioHardwarePropertyDefaultInputDevice,
                                           kAudioObjectPropertyScopeGlobal,
                                           kAudioObjectPropertyElementMain};
        OSStatus s = AudioObjectGetPropertyData(kAudioObjectSystemObject, &addr, 0, nullptr,
                                                &size, &device);
        if (s != noErr) return s;
    } else {
        CFStringRef uid = CFStringCreateWithCString(nullptr, device_id.c_str(), kCFStringEncodingUTF8);
        AudioObjectPropertyAddress addr = {kAudioHardwarePropertyTranslateUIDToDevice,
                                           kAudioObjectPropertyScopeGlobal,
                                           kAudioObjectPropertyElementMain};
        OSStatus s = AudioObjectGetPropertyData(kAudioObjectSystemObject, &addr, sizeof(uid), &uid,
                                                &size, &device);
        if (uid != nullptr) CFRelease(uid);
        if (s != noErr) return s;
    }
    if (device == kAudioObjectUnknown) return kAudioUnitErr_InvalidProperty;
    return AudioUnitSetProperty(unit, kAudioOutputUnitProperty_CurrentDevice,
                                kAudioUnitScope_Global, element, &device, sizeof(device));
#endif
}

}

#endif
