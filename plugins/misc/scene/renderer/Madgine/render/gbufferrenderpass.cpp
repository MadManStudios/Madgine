#include "../scenerendererlib.h"

#include "gbufferrenderpass.h"

#include "Madgine/render/camera.h"
#include "Madgine/render/pipelineinstance.h"
#include "Madgine/render/rendertarget.h"
#include "Madgine/scene/scenemanager.h"

#include "camerascenerenderdata.h"
#include "gbuffer_hlsl.h"
#include "scene_hlsl.h"
#include "scenerenderdata.h"

namespace Engine {
namespace Render {

    GBufferRenderPass::GBufferRenderPass(Scene::SceneManager &scene, SceneRenderData &renderData, Camera &camera, int priority)
        : mData(renderData.registerCamera(camera))
        , mPriority(priority)
        , mScene(scene)
    {
    }

    GBufferRenderPass::~GBufferRenderPass()
    {
        mData.unregister();
    }

    void GBufferRenderPass::setup(RenderTarget *target)
    {
        setupImpl(target, HLSL::scene_VS, &(HLSL::default_material | HLSL::gbuffer_encode));

        addDependency(&mData);
    }

    void GBufferRenderPass::shutdown(RenderTarget *target)
    {
        removeDependency(&mData);

        RenderPass::shutdown(target);
    }

    void GBufferRenderPass::render(RenderTarget *target, size_t iteration)
    {
        if (!mDefaultPipeline.available())
            return;

        Math::Vector2i size = target->renderSpace().mSize;
        float aspectRatio = float(size.x) / size.y;

        {
            auto perApplication = mPipelineInstance->mapParameters<HLSL::ScenePerApplication>(0);
            perApplication->p = target->getClipSpaceMatrix() * mData.getFrustum(aspectRatio).getProjectionMatrix();
            perApplication->time = std::chrono::duration_cast<std::chrono::duration<float>>(mScene.animationClock().lastTick().time_since_epoch()).count();
        }

        Math::Matrix4 v = mData.getViewMatrix();

        for (const auto &[key, objects] : mData.get(aspectRatio)) {

            // Objects with a material alpha below 1 cannot be blended in the G-buffer: a forward pass needs to draw them over the
            // lit image (CameraSceneRenderData::get)
            if (key.mTransparentContent)
                continue;

            GPUMeshLoader::Handle meshData = key.mMesh;
            PipelineLoader::Handle materialPipeline;
            ResourceBlock material = key.mMaterial;

            if (key.mMaterialShader) {
                materialPipeline.loadFromConfig({ .vs = HLSL::scene_VS, .ps = &(*key.mMaterialShader | HLSL::gbuffer_encode) });
            }

            if (materialPipeline && !materialPipeline.available()) {
                materialPipeline = mDefaultPipeline;
                material = {};
            }
            if (!materialPipeline) {
                materialPipeline = mDefaultPipeline;
            }

            {
                auto instanceData = mPipelineInstance->mapTempBuffer<HLSL::SceneInstanceData[]>(objects.size());
                std::ranges::transform(objects, instanceData.mData, [&](const EntityRenderData *o) {
                    Math::Matrix4 mv = v * o->mTransformMatrix;
                    return HLSL::SceneInstanceData {
                        mv.Transpose(),
                        mv.Inverse(),
                        o->mDiffuseColor,
                        Math::Vector4 { o->mEmissiveColor, 0.0f }
                    };
                });
            }

            mPipelineInstance->bindMesh(target, *key.mMesh);
            mPipelineInstance->renderInstanced(target, objects.size(), *materialPipeline, { material });
        }
    }

    int GBufferRenderPass::priority() const
    {
        return mPriority;
    }

    size_t GBufferRenderPass::targetCount(size_t) const
    {
        return 3;
    }

    std::string_view GBufferRenderPass::name() const
    {
        return "GBuffer";
    }

    void GBufferRenderPass::debugCameras(CallableView<void(const Camera &, std::string_view)> handler) const
    {
        mData.debugCameras(handler);
    }

}
}
