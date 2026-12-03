#include "../audiolib.h"

#include "audioapi.h"

#include "Generic/execution/binding.h"
#include "Generic/execution/execution.h"

#include "Meta/math/pi.h"
#include "Meta/math/vector2.h"

#include "Madgine/behavior/nativebehaviorcollector.h"
#include "Madgine/root/root.h"

#include "Meta/reflect/metatable_impl.h"
#include "Meta/serialize/serializetable_impl.h"

#include "senders/audiosenders.h"

METATABLE_BEGIN(Engine::Audio::AudioApi)
METATABLE_END(Engine::Audio::AudioApi)

VIRTUALUNIQUECOMPONENTBASE(Engine::Audio::AudioApi)

namespace Engine {
namespace Audio {

    AudioApi::AudioApi(Core::Root &root)
        : VirtualRootComponentBase(root)
    {
    }

    void AudioApi::process(void *&output, OutputFormat format, const float *source, size_t frameCount, size_t channels)
    {
        switch (format) {
        case I16: {

            int16_t *target = reinterpret_cast<int16_t *>(output);

            for (size_t i = 0; i < frameCount; ++i) {
                for (int j = 0; j < channels; ++j)
                    *target++ = static_cast<int16_t>(Math::clamp(*source++, -1.0f, 1.0f) * 32767.0f);
            }
            break;
        }
        case F: {
            float *target = reinterpret_cast<float *>(output);

            for (size_t i = 0; i < frameCount; ++i) {

                for (int j = 0; j < channels; ++j)
                    *target++ = *source++;
            }
            break;
        }
        default:
            throw 0;
        }
    }

    Reflect::Result attach(SampledSourceInterface *source, ChannelPtr channel)
    {
        if (!channel->addSource(source))
            return REFLECT_UNKNOWN_ERROR() << "Failed to attach Audio Source. Communication queue might be full";
        return {};
    }

    Reflect::Result AudioApi::addSourceToChannel(std::string_view name, SampledSourceInterface *source)
    {
        std::shared_ptr<Channel> channel = resolveChannel(name);

        if (!channel)
            return REFLECT_UNKNOWN_ERROR() << "Audio API failed to create Stream!";

        if (!channel->addSource(source))
            return REFLECT_UNKNOWN_ERROR() << "Failed to attach Audio Source. Communication queue might be full";
        return {};
    }

    ChannelPtr resolveChannel(std::string_view name)
    {
        auto it = AudioApi::getSingleton().mChannels.find(name);
        if (it == AudioApi::getSingleton().mChannels.end()) {
            std::shared_ptr<Channel> channel = AudioApi::getSingleton().createChannel();

            it = AudioApi::getSingleton().mChannels.try_emplace(std::string { name }, std::move(channel)).first;
        }
        return it->second;
    }

}
}

NATIVE_BEHAVIOR(play_sound, Engine::Audio::play_source<Engine::Audio::AudioLoader::Handle>, Engine::Behavior::InputParameter<"buffer", Engine::Audio::AudioLoader::Handle>, Engine::Behavior::InputParameter<"channel", std::string>)
