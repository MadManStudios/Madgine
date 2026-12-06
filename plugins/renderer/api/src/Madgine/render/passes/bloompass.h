#pragma once

#include "fullscreeneffectpass.h"
#include "blurpass.h"

namespace Engine {
namespace Render {

    struct MADGINE_RENDER_EXPORT BloomPass : FullScreenEffectPass {

        BloomPass(int priority, size_t blurIterations = 10);
        ~BloomPass();

        void setup(RenderTarget *target) override;
        void render(RenderTarget *target, size_t iteration) override;

        bool swapFlipFlopTextures(size_t) const override;

        std::string_view name() const override;

        void setInput(RenderTarget *input, size_t inputIndex = 0, RenderTarget *blurInput = nullptr, size_t blurIndex = 1);

        float mExposure = 1.0f;
        // Factor for the blurred bright parts added to the image
        float mBloomIntensity = 1.0f;

    private:

        BlurPass mBlur;
    };

}
}