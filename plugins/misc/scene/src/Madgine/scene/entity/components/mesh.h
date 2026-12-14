#pragma once

#include "Madgine/renderloaders/gpumeshloader.h"

#include "../entitycomponent.h"

namespace Engine {
namespace Scene {
    namespace Entity {

        struct MADGINE_SCENE_EXPORT Mesh : EntityComponent<Mesh> {

            const Render::GPUMeshData *data() const;

            Math::AABB aabb() const;

            bool worldVisible(Contextual<Entity &> entity) const;

            typename Render::GPUMeshLoader::Handle mMesh;

            uint32_t mMaterial = 0;

            bool mIsVisible = true;
            bool mInheritVisibility = false;
            bool mCastShadows = true;
        };

    }
}
}