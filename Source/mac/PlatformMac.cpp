#include "../Platform.h"

#include <CommonCrypto/CommonDigest.h>
#include <mach/mach.h>
#include <pthread/qos.h>
#include <sys/sysctl.h>

/*  The Mac's bodies of Platform.h's part (2), platform:: (docs/windows-port-plan.md, step S2). Each does what the
    lines it was gathered from do, by the same system call: AmpPage.cpp (the bundle's Resources), Amp.cpp and
    Remote.cpp (SHA-256 by CommonCrypto), Amp.cpp's costPercentOf and referencePercentAlone (the measuring priority)
    and Library::macModel; the footprint once came from StageArt.cpp, gone with the old Stage. Until the plan's step S4 puts those lines behind these,
    only `--test-platform` calls them. The Mac's bodies of parts (1) and (3) are where they were: Snapshot.mm,
    PluginScreen.mm and PluginScreen.cpp.
*/
namespace platform
{
juce::File resourcesFolder()
{
    return juce::File::getSpecialLocation (juce::File::currentApplicationFile).getChildFile ("Contents/Resources");
}

juce::String sha256Hex (const void* data, size_t bytes)
{
    // (in pieces: CommonCrypto counts a piece's bytes in 32 bits)
    CC_SHA256_CTX context;
    CC_SHA256_Init (&context);

    for (auto* at = static_cast<const unsigned char*> (data); bytes > 0;)
    {
        const auto piece = juce::jmin (bytes, (size_t) 1 << 30);
        CC_SHA256_Update (&context, at, (CC_LONG) piece);
        at += piece;
        bytes -= piece;
    }

    unsigned char digest[CC_SHA256_DIGEST_LENGTH];
    CC_SHA256_Final (digest, &context);
    return juce::String::toHexString (digest, CC_SHA256_DIGEST_LENGTH, 0);
}

// (the user-interactive class is the one the fast cores are given to: an override on this thread, ended by its token)
MeasuringPriority::MeasuringPriority()
    : token (pthread_override_qos_class_start_np (pthread_self(), QOS_CLASS_USER_INTERACTIVE, 0))
{
}

MeasuringPriority::~MeasuringPriority()
{
    if (token != nullptr)
        pthread_override_qos_class_end_np (static_cast<pthread_override_t> (token));
}

juce::String computerModel()
{
    char name[128] = {};
    size_t size = sizeof (name) - 1;

    if (sysctlbyname ("hw.model", name, &size, nullptr, 0) != 0)
        return "unknown";

    return juce::String (juce::CharPointer_UTF8 (name)).trim();
}

juce::int64 memoryFootprint()
{
    task_vm_info_data_t info {};
    mach_msg_type_number_t count = TASK_VM_INFO_COUNT;
    return task_info (mach_task_self(), TASK_VM_INFO, (task_info_t) &info, &count) == KERN_SUCCESS ? (juce::int64) info.phys_footprint : 0;
}
} // namespace platform
