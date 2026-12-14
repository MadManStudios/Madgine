#include "../clienttoolslib.h"

#include "im3drenderpass.h"

#include "Madgine/renderloaders/meshdata.h"
#include "Madgine/render/camera.h"
#include "Madgine/render/rendercontext.h"
#include "Madgine/render/rendertarget.h"
#include "Madgine/render/texturedescriptor.h"
#include "Madgine/render/pipelineinstance.h"

#include "im3d/im3d.h"
#include "im3d/im3d_internal.h"
#include "im3d_hlsl.h"

namespace Engine {
namespace Render {

    Im3DRenderPass::Im3DRenderPass(Im3D::Im3DContext *context, Camera *camera, int priority)
        : mContext(context)
        , mCamera(camera)
        , mPriority(priority)
    {
    }

    void Im3DRenderPass::setup(RenderTarget *target)
    {
        setupImpl(target, HLSL::im3d_VS, HLSL::im3d_PS);

        HLSL::im3d_PSResourceBlock0 block;
        mDefaultBlock = block.toResourceBlock(target->context()).first;
    }

    void Im3DRenderPass::shutdown(RenderTarget *target)
    {
        target->context()->destroyResourceBlock(mDefaultBlock);
    }

    void Im3DRenderPass::render(RenderTarget *target, size_t iteration)
    {
        if (!mDefaultPipeline.available())
            return;

        Im3D::Im3DContext *context = Im3D::SetCurrentContext(mContext);

        target->clearDepthBuffer();

        Math::Vector2i size = target->size();

        float aspectRatio = float(size.x) / size.y;

        {
            auto perApplication = mPipelineInstance->mapParameters<HLSL::Im3DPerApplication>(0);

            perApplication->p = target->getClipSpaceMatrix() * mCamera->getProjectionMatrix(aspectRatio);
        }

        for (const std::pair<const Im3DNativeMesh, std::vector<Math::Matrix4>> &p : mContext->mNativeMeshes) {
            mPipelineInstance->bindMesh(target, *p.first);

            for (const Math::Matrix4 &m : p.second) {
                {
                    auto perObject = mPipelineInstance->mapParameters<HLSL::Im3DPerObject>(2);

                    perObject->mv = m * mCamera->getViewMatrix();

                    perObject->hasTexture = false;
                    perObject->hasDistanceField = false;
                }

                mPipelineInstance->render(target, *mDefaultPipeline, {});
            }
        }

        for (std::pair<const Im3DTextureId, Im3D::Im3DContext::RenderData> &p : mContext->mRenderData) {

            {
                auto perObject = mPipelineInstance->mapParameters<HLSL::Im3DPerObject>(2);

                perObject->mv = mCamera->getViewMatrix();

                perObject->hasTexture = p.first != 0;
                perObject->hasDistanceField = bool(p.second.mFlags & RenderPassFlags_DistanceField);
            }

            ResourceBlock block { p.first };
            if (!block)
                block = mDefaultBlock;

            for (size_t i = 0; i < IM3D_MESHTYPE_COUNT; ++i) {
                if (!p.second.mVertices[i].empty()) {
                    {
                        auto vertices = mPipelineInstance->mapVertices<Im3D::Vertex[]>(target, p.second.mVertices[i].size());
                        std::ranges::copy(p.second.mVertices[i], vertices.mData);
                    }
                    {
                        auto indices = mPipelineInstance->mapIndices(target, p.second.mIndices[i].size());
                        std::ranges::copy(p.second.mIndices[i], indices.mData);
                    }
                    mPipelineInstance->setGroupSize(i + 1);
                    mPipelineInstance->render(target, *mDefaultPipeline, { block });
                }

                if (!p.second.mVertices2[i].empty()) {
                    {
                        auto vertices = mPipelineInstance->mapVertices<Im3D::Vertex2[]>(target, p.second.mVertices2[i].size());
                        std::ranges::copy(p.second.mVertices2[i], vertices.mData);
                    }
                    {
                        auto indices = mPipelineInstance->mapIndices(target, p.second.mIndices2[i].size());
                        std::ranges::copy(p.second.mIndices2[i], indices.mData);
                    }
                    mPipelineInstance->setGroupSize(i + 1);
                    mPipelineInstance->render(target, *mDefaultPipeline, { block });
                }
            }
        }

        Im3D::SetCurrentContext(context);
    }

    int Im3DRenderPass::priority() const
    {
        return mPriority;
    }

    std::string_view Im3DRenderPass::name() const
    {
        return "Im3D";
    }
}
}
