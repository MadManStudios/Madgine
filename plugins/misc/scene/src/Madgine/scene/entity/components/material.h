#pragma once

#include "Meta/math/color4.h"

#include "Madgine/render/resourceblock.h"
#include "Madgine/renderloaders/shaderobject.h"

#include "../entitycomponent.h"

namespace Engine {
namespace Scene {
    namespace Entity {

        struct ResourceBlockHolder {
            Render::UniqueResourceBlock mResourceBlock;
        };

        struct MADGINE_SCENE_EXPORT Material : EntityComponent<Material> {
            Render::TypedShaderObjectPtr<"LightingInput", "FragmentData", type_pack<HLSL::Generic>> mMaterialShader;
            std::shared_ptr<ResourceBlockHolder> mResourceBlock;

            Math::Color4 mDiffuseColor = { 1.0f, 1.0f, 1.0f, 1.0f };
        };

    }
}
}