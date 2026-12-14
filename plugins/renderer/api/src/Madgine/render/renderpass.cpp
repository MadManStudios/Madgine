#include "../renderlib.h"

#include "renderpass.h"

#include "Generic/containers/safeiterator.h"

#include "Madgine/render/pipelineinstance.h"

#include "Meta/reflect/metatable_impl.h"

#include "renderdata.h"
#include "rendertarget.h"

METATABLE_BEGIN(Engine::Render::RenderPass)
METATABLE_END(Engine::Render::RenderPass)

namespace Engine {
namespace Render {

    RenderPass::RenderPass() = default;
    RenderPass::~RenderPass() = default;

    void RenderPass::shutdown(RenderTarget *target)
    {
        mDefaultPipeline.reset();
        mPipelineInstance.reset();
    }

    void RenderPass::preRender(std::vector<Threading::TaskFuture<RenderFuture>> &dependencies, RenderContext *context)
    {
        for (RenderData *dep : Containers::safeIterate(mDependencies))
            dependencies.push_back(dep->update(context));
        for ([[maybe_unused]] const auto &fut : dependencies)
            assert(fut.valid());
    }

    const std::vector<RenderData *> &RenderPass::dependencies() const
    {
        return mDependencies;
    }

    void RenderPass::addDependency(RenderData *dep)
    {
        mDependencies.push_back(dep);
    }

    void RenderPass::removeDependency(RenderData *dep)
    {
        auto it = std::ranges::find(mDependencies, dep);
        assert(it != mDependencies.end());
        mDependencies.erase(it);
    }

    size_t RenderPass::iterations() const
    {
        return 1;
    }

    size_t RenderPass::targetIndex(size_t iteration) const
    {
        return 0;
    }

    size_t RenderPass::targetCount(size_t iteration) const
    {
        return 1;
    }

    size_t RenderPass::targetSubresourceIndex(size_t iteration) const
    {
        return 0;
    }

    bool RenderPass::swapFlipFlopTextures(size_t iteration) const
    {
        return false;
    }

    void RenderPass::setupImpl(RenderTarget *target, ShaderObjectPtr vs, ShaderObjectPtr ps, bool depthChecking)
    {
        PipelineSignature signature = vs->signature();
        if (ps) {
            signature = signature.merge(ps->signature());
        }

        mPipelineInstance = PipelineLoader::getSingleton().createInstance({ .bufferSizes = signature.mBufferSizes, .depthChecking = depthChecking });
        mDefaultPipeline.loadFromConfig({ .vs = vs, .ps = ps });
    }

}
}