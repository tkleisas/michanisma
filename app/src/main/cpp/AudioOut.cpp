#include "AudioOut.h"

#include "mich/engine.hpp"

#include <android/log.h>

#include <algorithm>
#include <cmath>

#define LOG_TAG "Michanisma"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#define LOGW(...) __android_log_print(ANDROID_LOG_WARN, LOG_TAG, __VA_ARGS__)

namespace mich {
namespace {

// Denormals in filter feedback cost a core on ARM. Set flush-to-zero on
// the audio thread itself; FPCR is per-thread.
void configureFp() {
#if defined(__aarch64__)
    uint64_t fpcr;
    asm volatile("mrs %0, fpcr" : "=r"(fpcr));
    fpcr |= (1ull << 24);  // FZ
    fpcr |= (1ull << 25);  // FZ16
    asm volatile("msr fpcr, %0" : : "r"(fpcr));
#endif
}

}  // namespace

oboe::Result AudioOut::start(Engine* engine) {
    mEngine = engine;

    auto open = [this](oboe::SharingMode sharing) {
        oboe::AudioStreamBuilder b;
        b.setDirection(oboe::Direction::Output)
            ->setPerformanceMode(oboe::PerformanceMode::LowLatency)
            ->setSharingMode(sharing)
            ->setFormat(oboe::AudioFormat::Float)
            ->setChannelCount(2)
            ->setSampleRate(48000)
            ->setUsage(oboe::Usage::Media)
            ->setContentType(oboe::ContentType::Music)
            ->setDataCallback(this);
        std::shared_ptr<oboe::AudioStream> stream;
        const oboe::Result r = b.openStream(stream);
        if (r != oboe::Result::OK) return r;
        mStream = stream;
        return r;
    };

    oboe::Result r = open(oboe::SharingMode::Exclusive);
    if (r != oboe::Result::OK) {
        LOGW("exclusive open failed (%s), trying shared",
             oboe::convertToText(r));
        r = open(oboe::SharingMode::Shared);
    }
    if (r != oboe::Result::OK || !mStream) {
        LOGW("audio open failed: %s", oboe::convertToText(r));
        return r;
    }

    mEngine->prepare(double(mStream->getSampleRate()));
    LOGI("stream: %d Hz, %d ch, %d frames/burst, sharing %d, api %s, "
         "buffer %d, capacity %d",
         mStream->getSampleRate(), mStream->getChannelCount(),
         mStream->getFramesPerBurst(), int(mStream->getSharingMode()),
         oboe::convertToText(mStream->getAudioApi()),
         mStream->getBufferSizeInFrames(), mStream->getBufferCapacityInFrames());

    const int32_t burst = mStream->getFramesPerBurst();
    const int32_t want = burst;  // one burst: lowest stable latency
    const auto sized = mStream->setBufferSizeInFrames(want);
    const int32_t got = sized ? sized.value() : -1;
    LOGI("buffer set to %d frames (wanted %d, burst %d)", got, want, burst);

    return mStream->requestStart();
}

void AudioOut::stop() {
    if (mStream) {
        mStream->requestStop();
        mStream->close();
        mStream.reset();
    }
    mEngine = nullptr;
}

oboe::DataCallbackResult AudioOut::onAudioReady(oboe::AudioStream* stream,
                                                void* audioData,
                                                int32_t numFrames) {
    if (!mEngine) return oboe::DataCallbackResult::Continue;
    if (!mFpConfigured) {
        configureFp();
        mFpConfigured = true;
    }

    const int channels = stream->getChannelCount();
    if (channels == 2) {
        mEngine->render(static_cast<float*>(audioData), numFrames, 2);
    } else {
        // Mono or unusual layout: render stereo into the scratch buffer.
        const int n = std::min<int>(numFrames, 4096);
        mEngine->render(mScratch, n, 2);
        auto* dst = static_cast<float*>(audioData);
        for (int i = 0; i < n; ++i)
            for (int c = 0; c < channels; ++c)
                dst[i * channels + c] = mScratch[i * 2 + 0];
    }
    ++mCallbacks;
    const auto* p = static_cast<const float*>(audioData);
    for (int i = 0; i < numFrames * channels; ++i)
        mSumSq += double(p[i]) * double(p[i]);
    mSumFrames += numFrames * channels;
    if (mSumFrames >= 48000 * 2) {
        const auto xr = mStream ? mStream->getXRunCount()
                                : oboe::ResultWithValue<int32_t>(-1);
        LOGI("rms %.4f over %d callbacks (%.1f s), buffer %d, xruns %d",
             std::sqrt(mSumSq / double(mSumFrames)), mCallbacks,
             double(mSumFrames) / (48000.0 * 2.0),
             mStream ? mStream->getBufferSizeInFrames() : -1,
             xr ? xr.value() : -1);
        mCallbacks = 0;
        mSumSq = 0.0;
        mSumFrames = 0;
    }
    return oboe::DataCallbackResult::Continue;
}

}  // namespace mich
