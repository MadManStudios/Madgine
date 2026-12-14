#pragma once

#include "Meta/math/frustum.h"

#include "Madgine/render/renderdata.h"
#include "Madgine/renderloaders/gpumeshloader.h"
#include "Madgine/renderloaders/shaderobject.h"

namespace Engine {
namespace Render {

    struct MADGINE_SCENE_RENDERER_EXPORT CameraSceneRenderData : RenderData {

        CameraSceneRenderData(SceneRenderData &renderData, Camera &camera);
        ~CameraSceneRenderData();

        Threading::ImmediateTask<RenderFuture> render(RenderContext *context) override;

        void unregister();

        float mMaxAspectRatio = 0.0f;
        size_t mRefCount = 0;

        SceneRenderData &mRenderData;

        struct NonInstancedData {
            GPUMeshLoader::Handle mMesh;
            Render::TypedShaderObjectPtr<"LightingInput", "FragmentData", type_pack<HLSL::Generic>> mMaterialShader;
            ResourceBlock mMaterial;
            bool mTransparentContent;

            auto operator<=>(const NonInstancedData &) const = default;
        };

        const std::map<NonInstancedData, std::vector<const EntityRenderData *>> &get(float aspectRatio);

        const Math::Matrix4 &getViewMatrix() const;
        Math::Frustum getFrustum(float aspectRatio) const;

        void debugCameras(CallableView<void(const Camera &, std::string_view)> handler) const;

    private:
        Math::Matrix4 mViewMatrix;
        Math::Frustum mFrustum;

        Camera &mCamera;

        std::map<NonInstancedData, std::vector<const EntityRenderData *>> mInstances;
    };

}
}