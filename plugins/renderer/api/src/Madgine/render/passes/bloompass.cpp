#include "../../renderlib.h"

#include "bloompass.h"

#include "Meta/math/matrix4.h"

#include "Madgine/render/texture.h"

#include "Meta/reflect/metatable_impl.h"

#include "../rendercontext.h"
#include "../rendertarget.h"
#include "../shaderfileobject.h"
#include "bloom_hlsl.h"

METATABLE_BEGIN(Engine::Render::BloomPass)
    MEMBER(mExposure)
    MEMBER(mBloomIntensity)
METATABLE_END(Engine::Render::BloomPass)

namespace Engine {
namespace Render {

    BloomPass::BloomPass(int priority, size_t blurIterations)
        : FullScreenEffectPass(priority)
        , mBlur(priority - 1, blurIterations)
    {
    }

    BloomPass::~BloomPass()
    {
    }

    void BloomPass::setup(RenderTarget *target)
    {
        setupImpl(target, HLSL::bloom_VS, HLSL::bloom_PS, { sizeof(HLSL::BloomData) });

        target->addRenderPass(&mBlur);
    }

    void BloomPass::render(RenderTarget *target, size_t iteration)
    {
        if (!mPipeline.available())
            return;

        mPipeline->bindResources(target, 2, inputTexture()->resourceBlock());
        mPipeline->bindResources(target, 3, target->texture(1)->resourceBlock());

        {
            auto data = mPipeline->mapParameters<HLSL::BloomData>(0);
            data->clipSpace = target->getClipSpaceMatrix();
            data->exposure = mExposure;
            data->bloomIntensity = mBloomIntensity;
        }

        mPipeline->renderQuad(target);
    }

    bool BloomPass::swapFlipFlopTextures(size_t) const
    {
        return true;
    }

    std::string_view BloomPass::name() const
    {
        return "Bloom";
    }

    void BloomPass::setInput(RenderTarget *input, size_t inputIndex, RenderTarget *blurInput, size_t blurIndex)
    {
        FullScreenEffectPass::setInput(input, inputIndex, blurInput, blurIndex);
        mBlur.setInput(blurInput ? blurInput : input, blurIndex);
    }

}
}