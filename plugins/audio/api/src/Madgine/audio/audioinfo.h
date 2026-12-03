#pragma once

namespace Engine {
namespace Audio {

    struct AudioInfo {
        uint8_t mChannels;
        uint8_t mBitsPerSample;
        uint32_t mSampleRate;
        int64_t mSampleCount;
        std::chrono::microseconds mDuration;
    };

}
}