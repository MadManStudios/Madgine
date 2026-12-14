#pragma once

#include "Generic/functor.h"

#include "Platform/filesystem/path.h"

#include "Madgine/render/resourceblock.h"

namespace HLSL {
struct Generic;
}

namespace Engine {
namespace Render {

    template <typename T>
    struct sizeof_helper {
        static constexpr size_t value = sizeof(T);
    };

    template <>
    struct sizeof_helper<void> {
        static constexpr size_t value = 0;
    };

    enum class ResourceBlockType {
        Texture,
        ConstantBuffer,
        StructuredBuffer
    };

    struct MADGINE_RENDERLOADERS_EXPORT ResourceBlockSignature {
        ResourceBlockSignature() = default;
        ResourceBlockSignature(std::initializer_list<ResourceBlockType> types);
        ResourceBlockSignature(const std::vector<std::variant<ConstTexturePtr, GPUPtr<void>, GPUPtr<Void[]>>> &data);

        ResourceBlockSignature merge(const ResourceBlockSignature &other) const;

        auto operator<=>(const ResourceBlockSignature &) const = default;

        std::vector<ResourceBlockType> mTypes;
    };

    struct MADGINE_RENDERLOADERS_EXPORT PipelineSignature {
        PipelineSignature() = default;
        PipelineSignature(std::string_view resultType, std::string_view inType, std::initializer_list<ResourceBlockSignature>, std::initializer_list<size_t> bufferSizes);

        PipelineSignature merge(const PipelineSignature &other) const;

        auto operator<=>(const PipelineSignature &) const = default;

        std::string_view mResultType;
        std::string_view mInType;
        std::vector<ResourceBlockSignature> mResourceBlocks;
        std::vector<size_t> mBufferSizes;
    };

    struct ShaderMetadata {
        Platform::Filesystem::Path mPath;
        std::vector<Platform::Filesystem::Path> mIncludePaths;
    };

    using ShaderObjectPtr = ShaderObjectBase *;
    using ShaderObjectRef = ShaderObjectBase &;

    struct MergedShaderObject;

    struct MADGINE_RENDERLOADERS_EXPORT ShaderObjectBase {

        ShaderObjectBase(std::vector<ShaderObjectPtr> dependencies);

        virtual void generate() const;

        std::chrono::file_clock::time_point timestamp() const;
        std::chrono::file_clock::time_point chainTimestamp() const;

        std::string name() const;

        virtual std::string entrypoint() const = 0;
        virtual const ShaderMetadata &metadata() const = 0;
        virtual PipelineSignature signature() const = 0;
        virtual void toHLSL(std::ostream &o) const = 0;
        virtual ResourceBlock defaultResources(size_t index, RenderContext *context) const = 0;

        ShaderObjectRef merge(ShaderObjectRef other);

        operator ShaderObjectPtr();

    protected:
        std::vector<ShaderObjectPtr> mDependencies;
        std::map<ShaderObjectPtr, MergedShaderObject> mDerivedShaders;
    };

    template <fixed_string R, fixed_string In, typename ResourceBlockTypePack, typename... ConstantBuffers>
    struct TypedShaderObjectRef;
    template <fixed_string R, fixed_string In, typename ResourceBlockTypePack, typename... ConstantBuffers>
    struct TypedShaderObjectPtr;

    template <typename Base, fixed_string R, fixed_string In, typename ResourceBlockTypePack, typename... ConstantBuffers>
    struct ShaderObject : Base {
        using Base::Base;

        template <typename Other>
        auto operator|(Other &&other) &
        {
            return TypedShaderObjectRef<R, In, ResourceBlockTypePack, ConstantBuffers...> { *this } | std::forward<Other>(other);
        }

        ResourceBlock defaultResources(size_t index, RenderContext *context) const override
        {
            static std::array<UniqueResourceBlock, ResourceBlockTypePack::size> sBlocks = [=]<size_t... Is>(std::index_sequence<Is...>) {
                return std::array<UniqueResourceBlock, ResourceBlockTypePack::size> { [=]<size_t I>(std::integral_constant<size_t, I>) -> UniqueResourceBlock {
                    using T = ResourceBlockTypePack::template select<I>;
                    if constexpr (std::same_as<T, void>) {
                        return {};
                    } else {
                        return T {}.toResourceBlock(context).first;
                    }
                }(std::integral_constant<size_t, Is> {})... };
            }(typename ResourceBlockTypePack::indices {});
            return sBlocks[index];
        }
    };

    MADGINE_RENDERLOADERS_EXPORT std::ostream &operator<<(std::ostream &out, const ShaderObjectPtr &p);

    struct MADGINE_RENDERLOADERS_EXPORT MergedShaderObject : ShaderObjectBase {
        MergedShaderObject(ShaderObjectRef first, ShaderObjectRef second);

        std::string entrypoint() const override;
        const ShaderMetadata &metadata() const override;
        PipelineSignature signature() const override;
        void toHLSL(std::ostream &o) const override;
        ResourceBlock defaultResources(size_t index, RenderContext *context) const override;

    private:
        ShaderMetadata mMetadata;
    };

    template <fixed_string R, fixed_string In, typename ResourceBlockTypePack, typename... ConstantBuffers>
    struct TypedShaderObjectRef {

        template <typename T1, typename T2>
        using F = typename std::conditional_t<std::is_void_v<T1>, std::type_identity<T2>, std::enable_if<Concepts::OneOf<T2, T1, void>, T1>>::type;

        template <fixed_string R2, fixed_string In2, typename MergedResourceBlockTypePack>
        struct helper {
            template <typename... T>
            using type = TypedShaderObjectRef<R2, In2, MergedResourceBlockTypePack, T...>;
        };

        template <typename Base, fixed_string R2, fixed_string In2, typename ResourceBlockTypePack2, typename... ConstantBuffers2>
        auto operator|(ShaderObject<Base, R2, In2, ResourceBlockTypePack2, ConstantBuffers2...> &o)
        {
            return operator|(TypedShaderObjectRef<R2, In2, ResourceBlockTypePack2, ConstantBuffers2...> { o });
        }

        template <fixed_string R2, typename ResourceBlockTypePack2, typename... ConstantBuffers2>
        auto operator|(const TypedShaderObjectRef<R2, R, ResourceBlockTypePack2, ConstantBuffers2...> &o)
        {

            constexpr size_t size = std::max(sizeof...(ConstantBuffers), sizeof...(ConstantBuffers2));
            using combinedBuffers = typename type_pack<ConstantBuffers...>::template resize<size>::template zip<F, typename type_pack<ConstantBuffers2...>::template resize<size>>;

            constexpr size_t size2 = std::max(ResourceBlockTypePack::size, ResourceBlockTypePack2::size);
            using combinedResources = ResourceBlockTypePack::template resize<size>::template zip<F, typename ResourceBlockTypePack2::template resize<size>>;

            return typename combinedBuffers::template instantiate<helper<R2, In, combinedResources>::template type> { mRef.merge(o.mRef) };
        }

        TypedShaderObjectPtr<R, In, ResourceBlockTypePack, ConstantBuffers...> operator&() const
        {
            return { &mRef };
        }

        ShaderObjectRef mRef;
    };

    template <fixed_string R, fixed_string In, typename ResourceBlockTypePack, typename... ConstantBuffers>
    struct TypedShaderObjectPtr {

        using meta_t = ShaderObjectBase *;

        TypedShaderObjectPtr() = default;
        TypedShaderObjectPtr(ShaderObjectPtr ptr)
            : mPtr(ptr)
        {
        }

        TypedShaderObjectRef<R, In, ResourceBlockTypePack, ConstantBuffers...> operator*() const
        {
            return { *mPtr };
        }

        operator ShaderObjectPtr() const
        {
            return mPtr;
        }

        ShaderObjectPtr customScopePtr()
        {
            return mPtr;
        }

        ShaderObjectPtr mPtr = nullptr;
    };

    struct ShaderCache {
        std::map<std::string, ShaderObjectRef, std::less<void>> mShaders;
    };

    MADGINE_RENDERLOADERS_EXPORT const ShaderCache &shaderCache();

    MADGINE_RENDERLOADERS_EXPORT Platform::Filesystem::Path shaderCacheDirectory();

    MADGINE_RENDERLOADERS_EXPORT void registerShader(std::string_view name, ShaderObjectRef object);    

}
}

#define SHADER(Object) static Engine::Guard CONCAT2(sGuard, __LINE__) { []() { Engine::Render::registerShader(#Object, Object); } };