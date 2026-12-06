#include "../../renderlib.h"

#include "fullscreeneffectpass.h"

#include "Meta/reflect/metatable_impl.h"

#include "../rendertarget.h"

METATABLE_BEGIN_BASE(Engine::Render::FullScreenEffectPass, Engine::Render::RenderPass)
METATABLE_END(Engine::Render::FullScreenEffectPass)

namespace Engine {
namespace Render {

    FullScreenEffectPass::FullScreenEffectPass(int priority)
        : mPriority(priority)
    {
    }

    void FullScreenEffectPass::onTargetResize(const Math::Vector2i &size)
    {
        mInput->resize(size);
    }

    int FullScreenEffectPass::priority() const
    {
        return mPriority;
    }

    void FullScreenEffectPass::setInput(RenderTarget *input, size_t inputIndex, RenderTarget *blurInput, size_t blurIndex)
    {
        // The input has to be rendered before this pass
        if (mInput)
            removeDependency(mInput);
        mInput = input;
        addDependency(input);
        mInputIndex = inputIndex;
    }

    RenderTarget *FullScreenEffectPass::input() const
    {
        return mInput;
    }

    ConstTexturePtr FullScreenEffectPass::inputTexture() const
    {
        return mInput->texture(mInputIndex);
    }

}
}