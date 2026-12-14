#pragma once

#include "Modules/threading/customclock.h"

#include "Madgine/render/renderdata.h"
#include "Madgine/render/resourceblock.h"
#include "Madgine/renderloaders/gpumeshloader.h"
#include "Madgine/renderloaders/shaderobject.h"
#include "Madgine/scene/entity/components/transform.h"

namespace Engine {
namespace Render {

    struct EntityRenderData {

        void ensureAlive(Scene::SceneManager &scene);
        void markDead();
        bool alive() const;

        Scene::Entity::Transform mPreviousTransform;

        Math::Matrix4 mTransformMatrix;

        size_t mLastRenderedFrame = 0;
        Threading::CustomTimepoint mLastUpdate = std::chrono::steady_clock::time_point::min();

        GPUMeshLoader::Handle mMesh;
        bool mCastShadows = true;
        GPUPtr<Math::Matrix4[]> mBones;
        TypedShaderObjectPtr<"LightingInput", "FragmentData", type_pack<HLSL::Generic>> mMaterialShader;
        ResourceBlock mResource;
        Math::Vector4 mDiffuseColor { 1.0f, 1.0f, 1.0f, 1.0f };
        Math::Vector3 mEmissiveColor = Math::Vector3::ZERO;

        // Cached Parent
        const Scene::Entity::EntityComponentStorage<Scene::Entity::Transform> *mParentTransform = nullptr;
        EntityRenderData *mParentData = nullptr;
    };

    struct MADGINE_SCENE_RENDERER_EXPORT SceneRenderData : RenderData {

        SceneRenderData(Scene::SceneManager &scene);
        SceneRenderData(const SceneRenderData &) = delete;

        ~SceneRenderData();

        virtual Threading::ImmediateTask<RenderFuture> render(RenderContext *context) override;

        void setup(RenderContext *context);
        void shutdown(RenderContext *context);

        ResourceBlock defaultMaterial();

        decltype(auto) data() const
        {
            return mData | std::views::filter(&EntityRenderData::alive);
        }

        void setInterpolating(bool interpolating);
        bool interpolating() const;

        CameraSceneRenderData &registerCamera(Camera &camera);

    protected:
        Threading::TaskQueue &queue(RenderContext *) override;

        void interpolateTransform(EntityRenderData &d, const Scene::Entity::EntityComponentStorage<Scene::Entity::Transform> &t, Scene::Entity::Entity &e);

        friend struct CameraSceneRenderData;
        void unregisterCamera(Camera &camera);

    private:
        Scene::SceneManager &mScene;

        UniqueResourceBlock mDefaultMaterial;

        std::deque<EntityRenderData> mData;
        std::atomic<size_t> mDataSize = 0;

        bool mInterpolate = true;

        std::map<Camera *, CameraSceneRenderData> mCameras;
    };

}
}