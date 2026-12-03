#pragma once

#include "../channel.h"

#include "Madgine/behavior/behavior.h"

namespace Engine {
namespace Audio {

    struct AudioOptions {
        float mVolume = 1.0f;
        float mPan = 0.0f;

        bool mLooping = false;
    };

    MADGINE_AUDIO_EXPORT Reflect::Result attach(SampledSourceInterface *source, ChannelPtr channel);
    MADGINE_AUDIO_EXPORT ChannelPtr resolveChannel(std::string_view name);
    
    template <typename Rec, Source Source>
    struct AudioSourceState : Execution::base_state<Rec>, SampledSourceInterface {

        AudioSourceState(Rec &&rec, std::string_view channelName, Source &&source)
            : AudioSourceState(std::forward<Rec>(rec), resolveChannel(channelName), std::forward<Source>(source))
        {
        }

        AudioSourceState(Rec &&rec, ChannelPtr channel, Source &&source)
            : Execution::base_state<Rec>(std::forward<Rec>(rec))
            , mChannel(std::move(channel))
            , mSource(std::forward<Source>(source).sample(mChannel->channels(), mChannel->sampleRate()))
        {
        }

        void start()
        {
            if (Reflect::Result result = attach(this, mChannel))
                this->mRec.set_error(std::move(*result.mError));
        }

        void stop()
        {
            mStopRequested.test_and_set();
        }

        std::pair<size_t, bool> render(float *output, size_t frameCount)
        {
            if (mStopRequested.test()) {
                this->mRec.set_done();
                return { 0, true };
            }
            auto [rendered, done] = mSource.render(output, frameCount);
            if (done) {
                this->mRec.set_value();
            }
            return { rendered, done };
        }

        ChannelPtr mChannel;
        SampledSource_t<Source> mSource;
        std::atomic_flag mStopRequested;
    };

    template <typename Channel, Source Source>
    struct AudioSourceSender {
        using is_sender = void;

        using result_type = Reflect::Error;
        template <template <typename...> typename Tuple>
        using value_types = Tuple<>;

        template <typename Rec>
        friend auto tag_invoke(Execution::connect_t, AudioSourceSender &&sender, Rec &&rec)
        {
            return AudioSourceState<Rec, Source> { std::forward<Rec>(rec), std::forward<Channel>(sender.mChannel), std::forward<Source>(sender.mSource) };
        }

        Channel mChannel;
        Source mSource;
    };

    template <Source Source>
    inline auto play_source(Source &&source, std::string_view channel)
    {
        return AudioSourceSender<std::string, Source> { std::string { channel }, std::forward<Source>(source) };
    }

    template <Source Source>
    inline auto play_source(Source &&source, ChannelPtr channel)
    {
        return AudioSourceSender<ChannelPtr, Source> { std::move(channel), std::forward<Source>(source) };
    }

}
}