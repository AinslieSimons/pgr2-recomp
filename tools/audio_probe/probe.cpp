// Core Audio probe for 5.1 output (not game code).
//
//   tools/audio_probe/build.sh            builds build/audio_probe
//   build/audio_probe                     lists every output device: streams, channel counts, nominal rates, the
//                                         preferred channel layout (what Audio MIDI Setup > Configure Speakers set)
//   build/audio_probe --play [device id]  plays a noise burst on each of the device's channels in turn (the default
//                                         output when no id is given), saying in the terminal which channel and which
//                                         speaker the layout names for it. Noise, so a subwoofer (LFE) is heard too.
//   build/audio_probe --queue [device id] plays a burst on each speaker of 5.1 the way the game will send it: an
//                                         AudioQueue of 6 channels tagged L R C LFE Ls Rs (as SDL3 opens it), Core Audio
//                                         mapping them onto the device by its configured speakers
//   --seconds S  each burst's length (default 1.5)    --level dB  the burst's level (default -18 dBFS)
#include <AudioToolbox/AudioToolbox.h>
#include <CoreAudio/CoreAudio.h>

#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <string>
#include <thread>
#include <vector>

static std::string CF(CFStringRef s) {
    if (!s) return "?";
    char b[512];
    if (!CFStringGetCString(s, b, sizeof b, kCFStringEncodingUTF8)) return "?";
    return b;
}

template <class T>
static bool Get(AudioObjectID obj, AudioObjectPropertySelector sel, AudioObjectPropertyScope scope, T& out) {
    AudioObjectPropertyAddress a{sel, scope, kAudioObjectPropertyElementMain};
    UInt32 size = sizeof(T);
    return AudioObjectGetPropertyData(obj, &a, 0, nullptr, &size, &out) == noErr;
}

static std::vector<uint8_t> GetBytes(AudioObjectID obj, AudioObjectPropertySelector sel, AudioObjectPropertyScope scope) {
    AudioObjectPropertyAddress a{sel, scope, kAudioObjectPropertyElementMain};
    UInt32 size = 0;
    if (AudioObjectGetPropertyDataSize(obj, &a, 0, nullptr, &size) != noErr || !size) return {};
    std::vector<uint8_t> b(size);
    if (AudioObjectGetPropertyData(obj, &a, 0, nullptr, &size, b.data()) != noErr) return {};
    b.resize(size);
    return b;
}

static const char* Label(AudioChannelLabel l) {
    switch (l) {
        case kAudioChannelLabel_Unknown: return "unknown";
        case kAudioChannelLabel_Unused: return "unused";
        case kAudioChannelLabel_Left: return "Left (front left)";
        case kAudioChannelLabel_Right: return "Right (front right)";
        case kAudioChannelLabel_Center: return "Center";
        case kAudioChannelLabel_LFEScreen: return "LFE (subwoofer)";
        case kAudioChannelLabel_LeftSurround: return "Left Surround";
        case kAudioChannelLabel_RightSurround: return "Right Surround";
        case kAudioChannelLabel_LeftCenter: return "Left Center";
        case kAudioChannelLabel_RightCenter: return "Right Center";
        case kAudioChannelLabel_CenterSurround: return "Center Surround";
        case kAudioChannelLabel_LeftSurroundDirect: return "Left Surround Direct (side)";
        case kAudioChannelLabel_RightSurroundDirect: return "Right Surround Direct (side)";
        case kAudioChannelLabel_RearSurroundLeft: return "Rear Surround Left";
        case kAudioChannelLabel_RearSurroundRight: return "Rear Surround Right";
        case kAudioChannelLabel_LFE2: return "LFE2";
        case kAudioChannelLabel_Mono: return "Mono";
        default: return nullptr;
    }
}

// the device's preferred layout as one label per channel (empty if it gives none)
static std::vector<AudioChannelLabel> Layout(AudioObjectID dev, std::string* how) {
    std::vector<uint8_t> b = GetBytes(dev, kAudioDevicePropertyPreferredChannelLayout, kAudioObjectPropertyScopeOutput);
    if (b.size() < offsetof(AudioChannelLayout, mChannelDescriptions)) return {};
    auto* l = reinterpret_cast<AudioChannelLayout*>(b.data());
    char t[128];
    std::snprintf(t, sizeof t, "tag 0x%08X, bitmap 0x%X, %u descriptions", l->mChannelLayoutTag, l->mChannelBitmap,
                  l->mNumberChannelDescriptions);
    if (how) *how = t;
    std::vector<AudioChannelLabel> labels;
    if (l->mChannelLayoutTag == kAudioChannelLayoutTag_UseChannelDescriptions) {
        for (UInt32 i = 0; i < l->mNumberChannelDescriptions; i++) labels.push_back(l->mChannelDescriptions[i].mChannelLabel);
        return labels;
    }
    // a tag or bitmap: let Core Audio expand it into descriptions
    AudioFormatPropertyID prop = l->mChannelLayoutTag == kAudioChannelLayoutTag_UseChannelBitmap
                                     ? kAudioFormatProperty_ChannelLayoutForBitmap
                                     : kAudioFormatProperty_ChannelLayoutForTag;
    const void* spec = prop == kAudioFormatProperty_ChannelLayoutForBitmap ? (const void*)&l->mChannelBitmap
                                                                          : (const void*)&l->mChannelLayoutTag;
    UInt32 size = 0;
    if (AudioFormatGetPropertyInfo(prop, sizeof(UInt32), spec, &size) != noErr) return {};
    std::vector<uint8_t> e(size);
    if (AudioFormatGetProperty(prop, sizeof(UInt32), spec, &size, e.data()) != noErr) return {};
    auto* x = reinterpret_cast<AudioChannelLayout*>(e.data());
    for (UInt32 i = 0; i < x->mNumberChannelDescriptions; i++) labels.push_back(x->mChannelDescriptions[i].mChannelLabel);
    return labels;
}

static std::string LabelName(AudioChannelLabel l) {
    if (const char* n = Label(l)) return n;
    return "label " + std::to_string(l);
}

static UInt32 OutputChannels(AudioObjectID dev) {
    std::vector<uint8_t> b = GetBytes(dev, kAudioDevicePropertyStreamConfiguration, kAudioObjectPropertyScopeOutput);
    if (b.empty()) return 0;
    auto* l = reinterpret_cast<AudioBufferList*>(b.data());
    UInt32 n = 0;
    for (UInt32 i = 0; i < l->mNumberBuffers; i++) n += l->mBuffers[i].mNumberChannels;
    return n;
}

static void List() {
    AudioObjectID def = 0;
    Get(kAudioObjectSystemObject, kAudioHardwarePropertyDefaultOutputDevice, kAudioObjectPropertyScopeGlobal, def);
    std::vector<uint8_t> b = GetBytes(kAudioObjectSystemObject, kAudioHardwarePropertyDevices, kAudioObjectPropertyScopeGlobal);
    const auto* ids = reinterpret_cast<const AudioObjectID*>(b.data());
    for (size_t i = 0; i < b.size() / sizeof(AudioObjectID); i++) {
        AudioObjectID dev = ids[i];
        UInt32 chans = OutputChannels(dev);
        if (!chans) continue;  // input only
        CFStringRef name = nullptr;
        Get(dev, kAudioObjectPropertyName, kAudioObjectPropertyScopeGlobal, name);
        UInt32 transport = 0;
        Get(dev, kAudioDevicePropertyTransportType, kAudioObjectPropertyScopeGlobal, transport);
        char tt[5] = {char(transport >> 24), char(transport >> 16), char(transport >> 8), char(transport), 0};
        Float64 rate = 0;
        Get(dev, kAudioDevicePropertyNominalSampleRate, kAudioObjectPropertyScopeGlobal, rate);
        std::printf("device %u%s: \"%s\"  transport '%s'  %u output channels  now at %.0f Hz\n", dev,
                    dev == def ? " (default output)" : "", CF(name).c_str(), tt, chans, rate);
        if (name) CFRelease(name);

        // each output stream: its current format and every format it can take
        std::vector<uint8_t> sb = GetBytes(dev, kAudioDevicePropertyStreams, kAudioObjectPropertyScopeOutput);
        const auto* streams = reinterpret_cast<const AudioStreamID*>(sb.data());
        for (size_t s = 0; s < sb.size() / sizeof(AudioStreamID); s++) {
            AudioStreamBasicDescription cur{};
            Get(streams[s], kAudioStreamPropertyPhysicalFormat, kAudioObjectPropertyScopeGlobal, cur);
            std::printf("  stream %zu: now %u ch, %.0f Hz, %u bit%s\n", s, cur.mChannelsPerFrame, cur.mSampleRate,
                        cur.mBitsPerChannel, cur.mFormatID == kAudioFormatLinearPCM ? " LPCM" : " (not LPCM)");
            std::vector<uint8_t> fb = GetBytes(streams[s], kAudioStreamPropertyAvailablePhysicalFormats, kAudioObjectPropertyScopeGlobal);
            const auto* f = reinterpret_cast<const AudioStreamRangedDescription*>(fb.data());
            std::string seen;
            for (size_t k = 0; k < fb.size() / sizeof(AudioStreamRangedDescription); k++) {
                char line[128];
                std::snprintf(line, sizeof line, "%u ch %.0f Hz %u bit%s", f[k].mFormat.mChannelsPerFrame, f[k].mFormat.mSampleRate,
                              f[k].mFormat.mBitsPerChannel, f[k].mFormat.mFormatID == kAudioFormatLinearPCM ? "" : " non-LPCM");
                if (seen.find(line) != std::string::npos) continue;
                seen += line;
                seen += "; ";
            }
            std::printf("    can take: %s\n", seen.c_str());
        }
        std::string how;
        std::vector<AudioChannelLabel> labels = Layout(dev, &how);
        std::printf("  preferred channel layout: %s\n", how.empty() ? "none given" : how.c_str());
        for (size_t c = 0; c < labels.size(); c++) std::printf("    channel %zu: %s\n", c + 1, LabelName(labels[c]).c_str());
        std::printf("\n");
    }
}

struct Tone {
    UInt32 channels = 2;
    std::atomic<int> active{-1};  // the channel playing, -1 none
    float gain = 0.125f;
    std::mt19937 rng{1};
    float lp = 0;  // a gentle low pass, so the noise is less harsh
};

static OSStatus Render(void* ref, AudioUnitRenderActionFlags*, const AudioTimeStamp*, UInt32, UInt32 frames, AudioBufferList* io) {
    auto* t = static_cast<Tone*>(ref);
    const int on = t->active.load();
    std::uniform_real_distribution<float> u(-1.0f, 1.0f);
    // non-interleaved: one buffer a channel
    for (UInt32 b = 0; b < io->mNumberBuffers; b++) std::memset(io->mBuffers[b].mData, 0, io->mBuffers[b].mDataByteSize);
    if (on < 0 || UInt32(on) >= io->mNumberBuffers) return noErr;
    auto* out = static_cast<float*>(io->mBuffers[on].mData);
    for (UInt32 i = 0; i < frames; i++) {
        t->lp += (u(t->rng) - t->lp) * 0.5f;
        out[i] = t->lp * t->gain * 2;
    }
    return noErr;
}

static int Play(AudioObjectID dev, double seconds, float level_db) {
    if (!dev) Get(kAudioObjectSystemObject, kAudioHardwarePropertyDefaultOutputDevice, kAudioObjectPropertyScopeGlobal, dev);
    const UInt32 chans = OutputChannels(dev);
    CFStringRef name = nullptr;
    Get(dev, kAudioObjectPropertyName, kAudioObjectPropertyScopeGlobal, name);
    std::printf("playing on device %u \"%s\", %u channels\n", dev, CF(name).c_str(), chans);
    if (name) CFRelease(name);
    if (!chans) return 1;
    std::vector<AudioChannelLabel> labels = Layout(dev, nullptr);

    AudioComponentDescription d{kAudioUnitType_Output, kAudioUnitSubType_HALOutput, kAudioUnitManufacturer_Apple, 0, 0};
    AudioComponent comp = AudioComponentFindNext(nullptr, &d);
    AudioUnit au = nullptr;
    if (!comp || AudioComponentInstanceNew(comp, &au) != noErr) return std::printf("no HAL output unit\n"), 1;
    if (AudioUnitSetProperty(au, kAudioOutputUnitProperty_CurrentDevice, kAudioUnitScope_Global, 0, &dev, sizeof dev) != noErr)
        return std::printf("cannot select device %u\n", dev), 1;
    Float64 rate = 48000;
    Get(dev, kAudioDevicePropertyNominalSampleRate, kAudioObjectPropertyScopeGlobal, rate);
    AudioStreamBasicDescription f{};
    f.mSampleRate = rate;
    f.mFormatID = kAudioFormatLinearPCM;
    f.mFormatFlags = kAudioFormatFlagIsFloat | kAudioFormatFlagIsPacked | kAudioFormatFlagIsNonInterleaved;
    f.mChannelsPerFrame = chans;
    f.mFramesPerPacket = 1;
    f.mBitsPerChannel = 32;
    f.mBytesPerFrame = f.mBytesPerPacket = 4;
    OSStatus e = AudioUnitSetProperty(au, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Input, 0, &f, sizeof f);
    if (e != noErr) return std::printf("format refused (%d)\n", int(e)), 1;
    // no channel map: the unit's input channel n is the device's channel n
    Tone tone;
    tone.channels = chans;
    tone.gain = std::pow(10.0f, level_db / 20.0f);
    AURenderCallbackStruct cb{Render, &tone};
    AudioUnitSetProperty(au, kAudioUnitProperty_SetRenderCallback, kAudioUnitScope_Input, 0, &cb, sizeof cb);
    if (AudioUnitInitialize(au) != noErr || AudioOutputUnitStart(au) != noErr) return std::printf("cannot start output\n"), 1;
    std::this_thread::sleep_for(std::chrono::milliseconds(500));
    for (UInt32 c = 0; c < chans; c++) {
        std::printf("  channel %u of %u  (the layout calls it: %s) ... ", c + 1, chans,
                    c < labels.size() ? LabelName(labels[c]).c_str() : "no layout");
        std::fflush(stdout);
        tone.active = int(c);
        std::this_thread::sleep_for(std::chrono::milliseconds(int(seconds * 1000)));
        tone.active = -1;
        std::printf("done\n");
        std::this_thread::sleep_for(std::chrono::milliseconds(700));
    }
    AudioOutputUnitStop(au);
    AudioUnitUninitialize(au);
    AudioComponentInstanceDispose(au);
    return 0;
}

// the game's path: an AudioQueue of 6 channels with the DVD_12 layout tag (L R C LFE Ls Rs), as SDL3's macOS output
static void QueueFill(void* ref, AudioQueueRef q, AudioQueueBufferRef b) {
    auto* t = static_cast<Tone*>(ref);
    const int on = t->active.load();
    const UInt32 frames = b->mAudioDataBytesCapacity / (4 * t->channels);
    auto* out = static_cast<float*>(b->mAudioData);
    std::memset(out, 0, b->mAudioDataBytesCapacity);
    std::uniform_real_distribution<float> u(-1.0f, 1.0f);
    for (UInt32 i = 0; i < frames && on >= 0; i++) {
        t->lp += (u(t->rng) - t->lp) * 0.5f;
        out[i * t->channels + on] = t->lp * t->gain * 2;
    }
    b->mAudioDataByteSize = frames * 4 * t->channels;
    AudioQueueEnqueueBuffer(q, b, 0, nullptr);
}

static int Queue(AudioObjectID dev, double seconds, float level_db) {
    if (!dev) Get(kAudioObjectSystemObject, kAudioHardwarePropertyDefaultOutputDevice, kAudioObjectPropertyScopeGlobal, dev);
    CFStringRef uid = nullptr, name = nullptr;
    Get(dev, kAudioDevicePropertyDeviceUID, kAudioObjectPropertyScopeGlobal, uid);
    Get(dev, kAudioObjectPropertyName, kAudioObjectPropertyScopeGlobal, name);
    std::printf("AudioQueue, 6 channels tagged L R C LFE Ls Rs, on device %u \"%s\" (%u channels)\n", dev, CF(name).c_str(),
                OutputChannels(dev));
    if (name) CFRelease(name);
    Tone tone;
    tone.channels = 6;
    tone.gain = std::pow(10.0f, level_db / 20.0f);
    AudioStreamBasicDescription f{};
    f.mSampleRate = 48000;
    f.mFormatID = kAudioFormatLinearPCM;
    f.mFormatFlags = kAudioFormatFlagIsFloat | kAudioFormatFlagIsPacked;
    f.mChannelsPerFrame = 6;
    f.mFramesPerPacket = 1;
    f.mBitsPerChannel = 32;
    f.mBytesPerFrame = f.mBytesPerPacket = 24;
    AudioQueueRef q = nullptr;
    OSStatus e = AudioQueueNewOutput(&f, QueueFill, &tone, nullptr, nullptr, 0, &q);
    if (e != noErr) return std::printf("no queue (%d)\n", int(e)), 1;
    if (uid) {
        e = AudioQueueSetProperty(q, kAudioQueueProperty_CurrentDevice, &uid, sizeof uid);
        if (e != noErr) std::printf("cannot select the device (%d), on the default output\n", int(e));
        CFRelease(uid);
    }
    AudioChannelLayout layout{};
    layout.mChannelLayoutTag = kAudioChannelLayoutTag_DVD_12;
    e = AudioQueueSetProperty(q, kAudioQueueProperty_ChannelLayout, &layout, sizeof layout);
    if (e != noErr) std::printf("layout refused (%d)\n", int(e));
    for (int i = 0; i < 3; i++) {
        AudioQueueBufferRef b = nullptr;
        AudioQueueAllocateBuffer(q, 1024 * 24, &b);
        QueueFill(&tone, q, b);
    }
    if (AudioQueueStart(q, nullptr) != noErr) return std::printf("cannot start the queue\n"), 1;
    std::this_thread::sleep_for(std::chrono::milliseconds(500));
    static const char* kNames[6] = {"front left", "front right", "centre", "LFE (subwoofer)", "surround left", "surround right"};
    for (int c = 0; c < 6; c++) {
        std::printf("  meant for: %-16s ... ", kNames[c]);
        std::fflush(stdout);
        tone.active = c;
        std::this_thread::sleep_for(std::chrono::milliseconds(int(seconds * 1000)));
        tone.active = -1;
        std::printf("done\n");
        std::this_thread::sleep_for(std::chrono::milliseconds(700));
    }
    AudioQueueStop(q, true);
    AudioQueueDispose(q, true);
    return 0;
}

int main(int argc, char** argv) {
    bool play = false, queue = false;
    AudioObjectID dev = 0;
    double seconds = 1.5;
    float level = -18;
    for (int i = 1; i < argc; i++) {
        std::string a = argv[i];
        if (a == "--play") {
            play = true;
            if (i + 1 < argc && argv[i + 1][0] != '-') dev = AudioObjectID(std::atoi(argv[++i]));
        } else if (a == "--queue") {
            queue = true;
            if (i + 1 < argc && argv[i + 1][0] != '-') dev = AudioObjectID(std::atoi(argv[++i]));
        } else if (a == "--seconds" && i + 1 < argc) {
            seconds = std::atof(argv[++i]);
        } else if (a == "--level" && i + 1 < argc) {
            level = float(std::atof(argv[++i]));
        } else {
            std::printf("usage: %s [--play [device id] | --queue [device id]] [--seconds S] [--level dB]\n", argv[0]);
            return 1;
        }
    }
    List();
    if (queue) return Queue(dev, seconds, level);
    return play ? Play(dev, seconds, level) : 0;
}
