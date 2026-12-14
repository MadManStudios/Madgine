#pragma once

#include "Meta/math/boundingbox.h"

#include "Madgine/render/resourceblock.h"
#include "Madgine/render/vertexformat.h"

namespace Engine {
namespace Render {

    struct GPUMeshData {


        Math::AABB mAABB;
        VertexFormat mFormat;
        size_t mGroupSize;
        size_t mElementCount;

        GPUPtr<Void[]> mVertices;
        GPUPtr<uint32_t[]> mIndices;
    };

}
}