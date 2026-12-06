#pragma once

#include "fullscreeneffectpass.h"

namespace Engine {
namespace Render {

    struct MADGINE_RENDER_EXPORT BlurPass : FullScreenEffectPass {

        BlurPass(int priority, size_t iterations = 10);

        void setup(RenderTarget *target) override;
        void render(RenderTarget *target, size_t iteration) override;

        size_t iterations() const override;
        bool swapFlipFlopTextures(size_t) const override;
        size_t targetIndex(size_t) const override;

        std::string_view name() const override;

    private:
        size_t mIterations;
    };

}
}