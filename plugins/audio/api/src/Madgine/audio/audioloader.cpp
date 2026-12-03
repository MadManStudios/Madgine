#include "../audiolib.h"

#include "audioloader.h"

#include "Generic/stream.h"

#include "Meta/reflect/metatable_impl.h"
#include "Meta/serialize/serializetable_impl.h"
#include "Meta/type/storageops_impl.h"

#include "util/oggdecode.h"

RESOURCELOADER(Engine::Audio::AudioLoader)

namespace Engine {
namespace Audio {

    AudioLoader::AudioLoader()
        : ResourceLoader(std::vector<std::string> { ".ogg" })
    {
    }

    Stream AudioLoader::Interface::Resource::readAsStream(AudioInfo &info)
    {
        return DecodeOggFile(info, ResourceLoader::Interface::Resource::readAsStream());
    }

    bool AudioLoader::loadImpl(AudioBuffer &data, const ResourceDataInfo &info)
    {
        Stream stream = info.resource()->readAsStream(data.mInfo);
        if (!stream)
            return false;

        size_t bufferSize = (data.mInfo.mBitsPerSample * data.mInfo.mSampleCount * data.mInfo.mChannels) / 8;

        std::unique_ptr<char[]> buffer = std::make_unique<char[]>(bufferSize);

        size_t actualSize = stream.read(buffer.get(), bufferSize);
        if (actualSize != bufferSize)
            LOG_WARNING("Mismatch loading audio-file: " << info.resource()->path() << " Diff: " << bufferSize - actualSize);

        data.mBuffer = { std::move(buffer), actualSize };

        return true;
    }

    void AudioLoader::unloadImpl(AudioBuffer &data)
    {
    }

    AudioLoader::ResampledSource AudioLoader::Handle::sample(uint8_t channels, uint32_t sampleRate)
    {
        return { { { *this, channels }, (*this)->mInfo.mSampleRate, sampleRate, channels } };
    }

    std::pair<size_t, bool> AudioLoader::SampledSource::render(float *output, size_t frameCount)
    {
        if (!mSource.available())
            return { 0, false };

        const AudioBuffer &buffer = *mSource;        

        const int16_t *data = static_cast<const int16_t *>(buffer.mBuffer.mData);

        size_t framesRemaining = buffer.mInfo.mSampleCount - mOffset;

        size_t renderFrames = std::min(frameCount, framesRemaining);

        for (size_t i = 0; i < renderFrames; ++i) {
            for (size_t channel = 0; channel < mChannels; ++channel) {
                output[i * mChannels + channel] = data[(mOffset + i) * buffer.mInfo.mChannels + (channel % buffer.mInfo.mChannels)] / 32768.0f;
            }
        }

        mOffset += renderFrames;

        return { renderFrames * mChannels, mOffset == buffer.mInfo.mSampleCount };
    }

    std::pair<size_t, bool> AudioLoader::ResampledSource::render(float *output, size_t frameCount)
    {
        return mResampler.render(output, frameCount);
    }

}
}
