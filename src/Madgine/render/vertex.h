#pragma once

#include "Generic/compound.h"

#include "Meta/math/color4.h"

namespace Engine {
namespace Render {

    struct VertexPos {
        using ctor = Math::Vector3;
        Math::Vector3 mPos;
    };

    struct VertexPosW {
        using ctor = float;
        float mW;
    };

    struct VertexPos2 {
        using ctor = Math::Vector2;
        Math::Vector2 mPos2;
    };

    struct VertexNormal {
        using ctor = Math::Vector3;
        Math::Vector3 mNormal;
    };

    struct VertexColor {
        VertexColor() = default;
        VertexColor(Math::Color4 color)
            : mColor(color)
        {
        }

        using ctor = Math::Color4;
        Math::Vector4 mColor;
    };

    struct VertexUV {
        using ctor = Math::Vector2;
        Math::Vector2 mUV;
    };

    struct VertexBoneIndices {
        using ctor = int[4];
        int mBoneIndices[4];
    };

    struct VertexBoneWeights {
        using ctor = float[4];
        float mBoneWeights[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
    };

    struct VertexUserData {
        using ctor = uint64_t;
        uint64_t mData;
    };

    using VertexElements = type_pack<
        VertexPos,
        VertexPosW,
        VertexPos2,
        VertexNormal,
        VertexColor,
        VertexUV,
        VertexBoneIndices,
        VertexBoneWeights,
        VertexUserData>;

    static constexpr size_t sVertexElementSizes[] = {
        sizeof(VertexPos),
        sizeof(VertexPosW),
        sizeof(VertexPos2),
        sizeof(VertexNormal),
        sizeof(VertexColor),
        sizeof(VertexUV),
        sizeof(VertexBoneIndices),
        sizeof(VertexBoneWeights),
        sizeof(VertexUserData)
    };

    using Vertex = Compound<
        VertexPos,
        VertexNormal,
        VertexColor>;

    using Vertex2 = Compound<
        VertexPos,
        VertexPos2,
        VertexColor,
        VertexUV>;

    using Vertex3 = Compound<
        VertexPos,
        VertexNormal,
        VertexUV>;

    using Vertex4 = Compound<
        VertexPos,
        VertexNormal,
        VertexColor,
        VertexBoneIndices,
        VertexBoneWeights>;

    using Vertex5 = Compound<
        VertexPos,
        VertexNormal,
        VertexUV,
        VertexBoneIndices,
        VertexBoneWeights>;

}
}