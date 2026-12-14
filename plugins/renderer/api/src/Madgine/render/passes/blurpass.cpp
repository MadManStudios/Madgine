#include "../../renderlib.h"

#include "blurpass.h"

#include "Madgine/render/pipelineinstance.h"
#include "Madgine/renderloaders/shaderfileobject.h"

#include "../rendertarget.h"
#include "blur_hlsl.h"

namespace Engine {
namespace Render {

    BlurPass::BlurPass(int priority, size_t iterations)
        : FullScreenEffectPass(priority)
        , mIterations(iterations)
    {
    }

    void BlurPass::setup(RenderTarget *target)
    {
        setupImpl(target, HLSL::blur_VS, HLSL::blur_PS);
    }

    void BlurPass::render(RenderTarget *target, size_t iteration)
    {
        if (!mDefaultPipeline.available())
            return;

        {
            auto data = mPipelineInstance->mapParameters<HLSL::BlurData>(0);
            data->clipSpace = target->getClipSpaceMatrix();
            data->horizontal = iteration % 2;
            data->textureSize = input()->size();
        }

        mPipelineInstance->renderQuad(target, *mDefaultPipeline, { iteration == 0 ? inputTexture()->resourceBlock() : target->texture(1)->resourceBlock() });
    }

    size_t BlurPass::iterations() const
    {
        return mIterations;
    }

    bool BlurPass::swapFlipFlopTextures(size_t) const
    {
        return true;
    }

    size_t BlurPass::targetIndex(size_t) const
    {
        return 1;
    }

    std::string_view BlurPass::name() const
    {
        return "Blur";
    }

}
}