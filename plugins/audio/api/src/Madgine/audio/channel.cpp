#include "../audiolib.h"

#include "channel.h"

namespace Engine {
namespace Audio {

    Channel::Channel(size_t channels, size_t sampleRate)
        : mChannels(channels)
        , mSampleRate(sampleRate)
    {
    }

    Channel::~Channel()
    {
        assert(mSources.empty());
        assert(mNewSourceQueue.pop() == nullptr);
    }

    bool Channel::addSource(SampledSourceInterface *source)
    {
        return mNewSourceQueue.push(source);
    }

    size_t Channel::channels() const
    {
        return mChannels;
    }

    size_t Channel::sampleRate() const
    {
        return mSampleRate;
    }

    size_t Channel::render(float *output, size_t frameCount)
    {

        while (SampledSourceInterface *newSource = mNewSourceQueue.pop()) {
            mSources.push_back(newSource);
        }

        for (size_t i = 0; i < frameCount * mChannels; ++i)
            output[i] = 0.0f;

        std::erase_if(mSources, [&](SampledSourceInterface *source) {
            float buffer[2048];
            assert(frameCount * mChannels <= 2048);

            auto [rendered, done] = source->render(buffer, frameCount);

            for (size_t i = 0; i < rendered; ++i) {
                output[i] += buffer[i];
            }
            return done;
        });

        for (size_t i = 0; i < frameCount * mChannels; ++i)
            output[i] *= mVolume;

        return frameCount * mChannels;
    }

    bool Channel::Queue::push(SampledSourceInterface *source)
    {
        uint32_t writeIndex = mWriteIndex.load();
        do {
            if (writeIndex - mReadIndex.load() >= 16)
                return false;
        } while (!mWriteIndex.compare_exchange_weak(writeIndex, writeIndex + 1));

        SampledSourceInterface *prev = mRingBuffer[writeIndex % 16].exchange(source);
        assert(!prev);
        return true;
    }

    SampledSourceInterface *Channel::Queue::pop()
    {
        uint32_t readIndex = mReadIndex.load();
        if (readIndex == mWriteIndex.load())
            return nullptr;
        SampledSourceInterface *result = mRingBuffer[readIndex % 16].exchange(nullptr);
        if (result)
            ++mReadIndex;
        return result;
    }

    /* std::pair<size_t, bool> ChannelPtr::render(float *output, size_t frameCount)
    {
        return { mPtr->render(output, frameCount), false };
    }*/

}
}