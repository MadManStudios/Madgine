#include "../scenerendererlib.h"

#include "scenerenderpass.h"

#include "Meta/math/transformation.h"

#include "Madgine/render/camera.h"
#include "Madgine/render/pipelineinstance.h"
#include "Madgine/render/rendercontext.h"
#include "Madgine/render/rendertarget.h"
#include "Madgine/scene/entity/components/material.h"
#include "Madgine/scene/entity/components/mesh.h"
#include "Madgine/scene/entity/components/pointlight.h"
#include "Madgine/scene/entity/components/skeleton.h"
#include "Madgine/scene/entity/components/transform.h"
#include "Madgine/scene/entity/entity.h"
#include "Madgine/scene/scenemanager.h"

#include "Meta/reflect/metatable_impl.h"

#include "camerascenerenderdata.h"
#include "frustumculling.h"
#include "lighting_hlsl.h"
#include "scene_hlsl.h"
#include "exposure_hlsl.h"
#include "scenemainwindowcomponent.h"

METATABLE_BEGIN(Engine::Render::SceneRenderPass)
    MEMBER(mLightConstantFactor)
    MEMBER(mLightLinearFactor)
    MEMBER(mLightSquaredFactor)
    MEMBER(mExposure)
METATABLE_END(Engine::Render::SceneRenderPass)

namespace Engine {
namespace Render {

    SceneRenderPass::SceneRenderPass(Scene::SceneManager &scene, SceneRenderData &renderData, PointShadowRenderData &pointShadowRenderData, Camera &camera, int priority)
        : mData(renderData.registerCamera(camera))
        , mShadowPass(scene, renderData, camera, 50)
        , mPointShadowRenderData(pointShadowRenderData)
        , mPriority(priority)
        , mScene(scene)
    {
    }

    SceneRenderPass::~SceneRenderPass()
    {
        mData.unregister();
    }

    void SceneRenderPass::setup(RenderTarget *target)
    {
        mShadowMap = target->context()->createRenderTexture({ static_cast<int>(ShadowRenderPass::sShadowMapSize), static_cast<int>(ShadowRenderPass::sShadowMapSize) }, { .mName = "ShadowMap", .mType = TextureType_2DMultiSample, .mCreateDepthBufferView = true, .mSamples = 4, .mTextureCount = 0 });

        mShadowMap->addRenderPass(&mShadowPass);
        
        setupImpl(target, HLSL::scene_VS, &(HLSL::default_material | HLSL::lighting | HLSL::exposure));

        addDependency(&mData);
        addDependency(mShadowMap.get());
        addDependency(&mPointShadowRenderData);

        std::vector<std::variant<ConstTexturePtr, GPUPtr<void>, GPUPtr<Void[]>>> textures;
        std::ranges::move(mPointShadowRenderData.depthTextures(), std::back_inserter(textures));
        textures.insert(textures.begin(), mShadowMap->depthTexture());
        mShadowResourceBlock = target->context()->createResourceBlock(std::move(textures));
    }

    void SceneRenderPass::shutdown(RenderTarget *target)
    {
        removeDependency(&mData);
        removeDependency(mShadowMap.get());
        removeDependency(&mPointShadowRenderData);

        RenderPass::shutdown(target);

        mShadowMap.reset();

        target->context()->destroyResourceBlock(mShadowResourceBlock);
    }

    void SceneRenderPass::render(Render::RenderTarget *target, size_t iteration)
    {
        if (!mDefaultPipeline.available())
            return;

        Math::Vector2i size = target->renderSpace().mSize;

        float aspectRatio = float(size.x) / size.y;
        mShadowPass.mAspectRatio = aspectRatio;

        {
            auto perApplication = mPipelineInstance->mapParameters<HLSL::ScenePerApplication>(0);

            perApplication->p = target->getClipSpaceMatrix() * mData.getFrustum(aspectRatio).getProjectionMatrix();
            perApplication->time = std::chrono::duration_cast<std::chrono::duration<float>>(mScene.animationClock().lastTick().time_since_epoch()).count();
        }

        Math::Matrix4 v = mData.getViewMatrix();

        {
            auto perFrame = mPipelineInstance->mapParameters<HLSL::LightPerFrame>(1);

            perFrame->ambient = Math::Vector3 { mScene.mAmbientLightColor };

            perFrame->light.caster.reprojectionMatrix = mShadowPass.viewProjectionMatrix() * v.Inverse();

            perFrame->light.caster.shadowSamples = 4;

            perFrame->light.light.color = Math::Vector3 { mScene.mSunLightColor };
            perFrame->light.light.dir = (v * Math::Vector4 { mScene.mSunLightDirection, 0.0f }).xyz();
            perFrame->light.light.orthographic = mScene.mSunLightOrthographic;

            // The forward renderer supports two point lights, both with shadow maps: the first two shadow casting lights
            // that are switched on (see PointShadowRenderPass)
            size_t i = 0;
            for (auto &[light, entity] : mScene.entityComponentList<Scene::Entity::PointLight>()) {
                if (!light.castsShadow())
                    continue;
                if (i == 2) {
                    LOG_WARNING_ONCE("Too many shadow casting point lights in scene for the forward renderer!");
                    break;
                }
                Scene::Entity::Transform *t = entity.getComponent<Scene::Entity::Transform>();
                if (t) {
                    float range = light.mRange;
                    perFrame->pointLights[i].light.position = (v * Math::Vector4 { t->worldPosition(entity), 1.0f }).xyz();
                    perFrame->pointLights[i].light.color = Math::Vector3 { light.mColor } * light.mIntensity;
                    perFrame->pointLights[i].light.constantFactor = mLightConstantFactor;
                    perFrame->pointLights[i].light.linearFactor = mLightLinearFactor / range;
                    perFrame->pointLights[i].light.squaredFactor = mLightSquaredFactor / (range * range);
                    perFrame->pointLights[i].caster.reprojectionMatrix = v.Inverse();
                }
                ++i;
            }
            perFrame->pointLightCount = static_cast<int>(i);
        }

        {
            auto exposureData = mPipelineInstance->mapParameters<HLSL::ExposureData>(2);
            exposureData->exposure = mExposure;
        }

        for (const auto &[key, objects] : mData.get(aspectRatio)) {
            GPUMeshLoader::Handle meshData = key.mMesh;
            PipelineLoader::Handle materialPipeline;
            ResourceBlock material = key.mMaterial;

            if (key.mMaterialShader) {
                materialPipeline.loadFromConfig({ .vs = HLSL::scene_VS, .ps = &(*key.mMaterialShader | HLSL::lighting | HLSL::exposure) });
                materialPipeline.setPersistent(true);
            }

            if (materialPipeline && !materialPipeline.available()) {
                materialPipeline = mDefaultPipeline;
                material = {};
            }
            if (!materialPipeline) {
                materialPipeline = mDefaultPipeline;
            }
            if (!material) {
                material = mData.mRenderData.defaultMaterial();
            }

            {
                auto instanceData = mPipelineInstance->mapTempBuffer<HLSL::SceneInstanceData[]>(objects.size());

                std::ranges::transform(objects, instanceData.mData, [&](const EntityRenderData *o) {
                    Math::Matrix4 mv = v * o->mTransformMatrix;
                    return HLSL::SceneInstanceData {
                        mv.Transpose(),
                        mv.Inverse() /*.Transpose().Transpose()*/,
                        o->mDiffuseColor,
                        Math::Vector4 { 1.0f, 1.0f, 1.0f, 1.0f },
                        Math::Vector4 { o->mEmissiveColor, 0.0f },
                        // o.mBones
                    };
                });
            }

            mPipelineInstance->bindMesh(target, *meshData);
            mPipelineInstance->renderInstanced(target, objects.size(), *materialPipeline, { material, mShadowResourceBlock });
            // mPipeline->renderMeshInstanced(target, std::move(instanceData), meshData);
        }
    }

    int SceneRenderPass::priority() const
    {
        return mPriority;
    }

    size_t SceneRenderPass::targetCount(size_t) const
    {
        return 2;
    }

    std::string_view SceneRenderPass::name() const
    {
        return "Scene";
    }

    void SceneRenderPass::debugCameras(CallableView<void(const Camera &, std::string_view)> handler) const
    {
        mData.debugCameras(handler);
    }

}
}
