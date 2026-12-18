#pragma once

namespace Engine {
namespace Render {

    struct Pipeline;
    struct GPUMeshData;
    struct Texture;
    struct Material;
    struct Glyph;
    struct TypeFace;

    typedef int RenderPassFlags;

    struct RenderFuture;

    struct ResourceBlock;
    struct UniqueResourceBlock;

    using ConstTexturePtr = std::shared_ptr<const Texture>;
    using TexturePtr = std::shared_ptr<Texture>;

    template <typename T>
    struct GPUPtr;

    struct ConstantValues;

    using ResourceBlockMember = std::variant<GPUPtr<void>, GPUPtr<Void[]>, ConstTexturePtr>;

}
}