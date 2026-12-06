#include "../../renderlib.h"

#include "blurpass.h"

#include "Meta/math/matrix4.h"

#include "Madgine/render/texture.h"
#include "Madgine/render/texturedescriptor.h"

#include "../shaderfileobject.h"
#include "blur_hlsl.h"

#include "../rendercontext.h"
#include "../rendertarget.h"

namespace Engine {
namespace Render {

    BlurPass::BlurPass(int priority, size_t iterations)
        : FullScreenEffectPass(priority)
        , mIterations(iterations)
    {
    }

    void BlurPass::setup(RenderTarget *target)
    {
        setupImpl(target, HLSL::blur_VS, HLSL::blur_PS, { sizeof(HLSL::BlurData) });
    }

    void BlurPass::render(RenderTarget *target, size_t iteration)
    {
        if (!mPipeline.available())
            return;

        {
            auto data = mPipeline->mapParameters<HLSL::BlurData>(0);
            data->clipSpace = target->getClipSpaceMatrix();
            data->horizontal = iteration % 2;
            data->textureSize = input()->size();
        }

        if (iteration == 0) {
            mPipeline->bindResources(target, 2, inputTexture()->resourceBlock());
        } else {
            mPipeline->bindResources(target, 2, target->texture(1)->resourceBlock());
        }

        mPipeline->renderQuad(target);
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