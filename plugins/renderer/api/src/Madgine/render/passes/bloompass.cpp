#include "../../renderlib.h"

#include "bloompass.h"

#include "Madgine/render/pipelineinstance.h"
#include "Madgine/renderloaders/shaderfileobject.h"

#include "Meta/reflect/metatable_impl.h"

#include "../rendertarget.h"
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
        setupImpl(target, HLSL::bloom_VS, HLSL::bloom_PS);

        target->addRenderPass(&mBlur);
    }

    void BloomPass::render(RenderTarget *target, size_t iteration)
    {
        if (!mDefaultPipeline.available())
            return;

        {
            auto data = mPipelineInstance->mapParameters<HLSL::BloomData>(0);
            data->clipSpace = target->getClipSpaceMatrix();
            data->exposure = mExposure;
            data->bloomIntensity = mBloomIntensity;
        }

        mPipelineInstance->renderQuad(target, *mDefaultPipeline, { inputTexture()->resourceBlock(), target->texture(1)->resourceBlock() });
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