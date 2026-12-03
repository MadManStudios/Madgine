#pragma once

namespace Engine {
namespace Audio {

    // Returns the written value count and a bool indicating the source is done, when true

    template <typename T>
    concept SampledSource = requires(T &t, float *output, size_t frameCount) {
        { t.render(output, frameCount) } -> std::same_as<std::pair<size_t, bool>>;
    };

    template <typename T>
    concept Source = requires(T &t, uint8_t channels, uint32_t sampleRate) {
        { t.sample(channels, sampleRate) } -> SampledSource;
    };

    template <typename T>
    using SampledSource_t = decltype(std::declval<T>().sample(0, 0));

    struct SampledSourceInterface {
        virtual std::pair<size_t, bool> render(float *output, size_t frameCount) = 0;
    };

}
}