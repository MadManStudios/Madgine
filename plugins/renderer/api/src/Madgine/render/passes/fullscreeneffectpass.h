#pragma once

#include "../renderpass.h"

namespace Engine {
namespace Render {

    struct MADGINE_RENDER_EXPORT FullScreenEffectPass : RenderPass {

        FullScreenEffectPass(int priority);        

        void onTargetResize(const Math::Vector2i &size) override;

        int priority() const override;

        void setInput(RenderTarget *input, size_t inputIndex = 0, RenderTarget *blurInput = nullptr, size_t blurIndex = 1);

        RenderTarget *input() const;

        ConstTexturePtr inputTexture() const;

    private:
        int mPriority;

        size_t mInputIndex = 0;
        RenderTarget *mInput = nullptr;
    };

}
}