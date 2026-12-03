#pragma once

#include "concepts.h"

namespace Engine {
namespace Audio {

    template <SampledSource Source>
    struct SampledSourceWrapper : SampledSourceInterface {
        std::pair<size_t, bool> render(float *output, size_t frameCount) override
        {
            auto [rendered, done] = mSource.render(output, frameCount);
            if (done)
                delete this;
            return { rendered, done };
        }

        Source mSource;
    };

    struct MADGINE_AUDIO_EXPORT Channel {

        Channel(size_t channels, size_t sampleRate);
        ~Channel();

        size_t render(float *output, size_t frameCount);

        bool addSource(SampledSourceInterface *source);
        bool addSource(Source auto &&source)
        {
            auto &&sampled = std::forward<decltype(source)>(source).sample(mChannels, mSampleRate);
            return addSource(new SampledSourceWrapper<decltype(sampled)> { std::forward<decltype(sampled)>(sampled) });
        }

        size_t channels() const;
        size_t sampleRate() const;

        std::atomic<float> mVolume = 1.0f;

    protected:
        size_t mChannels;
        size_t mSampleRate;

    private:
        struct Queue {

            bool push(SampledSourceInterface *source);
            SampledSourceInterface *pop();

            std::array<std::atomic<SampledSourceInterface *>, 16> mRingBuffer;
            std::atomic<uint32_t> mWriteIndex = 0;
            std::atomic<uint32_t> mReadIndex = 0;
        };

        Queue mNewSourceQueue;
        std::vector<SampledSourceInterface *> mSources;
    };

    using ChannelPtr = std::shared_ptr<Channel>;

}
}