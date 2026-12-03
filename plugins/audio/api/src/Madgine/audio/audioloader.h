#pragma once

#include "Madgine/resources/resourceloader.h"

#include "audiobuffer.h"
#include "util/sincresampler.h"

namespace Engine {
namespace Audio {

    struct AudioBuffer;

    struct MADGINE_AUDIO_EXPORT AudioLoader : Resources::ResourceLoader<AudioLoader, AudioBuffer> {

        struct Interface : ResourceLoader::Interface {
            struct MADGINE_AUDIO_EXPORT Resource : ResourceLoader::Interface::Resource {
                using ResourceLoader::Interface::Resource::Resource;

                Stream readAsStream(AudioInfo &info);
            };
        };

        struct ResampledSource;

        struct MADGINE_AUDIO_EXPORT Handle : ResourceLoader::Handle {

            using ResourceLoader::Handle::Handle;
            Handle(ResourceLoader::Handle handle)
                : ResourceLoader::Handle(std::move(handle))
            {
            }

            ResampledSource sample(uint8_t channels, uint32_t sampleRate);
        };

        struct SampledSource {

            std::pair<size_t, bool> render(float *output, size_t frameCount);

            Handle mSource;
            size_t mChannels;

            size_t mOffset = 0;
        };

        struct MADGINE_AUDIO_EXPORT ResampledSource {
            std::pair<size_t, bool> render(float *output, size_t frameCount);

            SincResampler<SampledSource> mResampler;
        };

        AudioLoader();

        bool loadImpl(AudioBuffer &data, const ResourceDataInfo &info);
        void unloadImpl(AudioBuffer &data);
    };

}

namespace Serialize {
    template <>
    struct Operations<Audio::AudioLoader::Handle> : Operations<Audio::AudioLoader::Base::Handle> { };
}

}