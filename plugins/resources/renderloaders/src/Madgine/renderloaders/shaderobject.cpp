#include "../renderloaderslib.h"

#include "shaderobject.h"

#include "Platform/filesystem/fsapi.h"
#include "Platform/filesystem/path.h"

#include "Madgine/render/ptr.h"

#include "Meta/reflect/metatable_impl.h"

METATABLE_BEGIN(Engine::Render::ShaderObjectBase)
METATABLE_END(Engine::Render::ShaderObjectBase)

namespace Engine {
namespace Render {

    ResourceBlockSignature::ResourceBlockSignature(std::initializer_list<ResourceBlockType> types)
        : mTypes(types)
    {
    }

    PipelineSignature::PipelineSignature(std::string_view resultType, std::string_view inType, std::initializer_list<ResourceBlockSignature> blocks, std::initializer_list<size_t> bufferSizes)
        : mInType(inType)
        , mResultType(resultType)
        , mResourceBlocks(blocks)
        , mBufferSizes(bufferSizes)
    {
    }

    ResourceBlockSignature::ResourceBlockSignature(const std::vector<std::variant<ConstTexturePtr, GPUPtr<void>, GPUPtr<Void[]>>> &data)
    {
        std::ranges::transform(data, std::back_inserter(mTypes), [](const std::variant<ConstTexturePtr, GPUPtr<void>, GPUPtr<Void[]>> &v) {
            return std::visit(overloaded {
                                  [](const ConstTexturePtr &) {
                                      return ResourceBlockType::Texture;
                                  },
                                  [](const GPUPtr<void> &) {
                                      return ResourceBlockType::ConstantBuffer;
                                  },
                                  [](const GPUPtr<Void[]> &) {
                                      return ResourceBlockType::StructuredBuffer;
                                  } },
                v);
        });
    }

    ResourceBlockSignature ResourceBlockSignature::merge(const ResourceBlockSignature &other) const
    {
        ResourceBlockSignature result;
        for (size_t i = 0; i < std::max(mTypes.size(), other.mTypes.size()); ++i) {
            if (i >= mTypes.size()) {
                result.mTypes.push_back(other.mTypes[i]);
            } else if (i >= other.mTypes.size()) {
                result.mTypes.push_back(mTypes[i]);
            } else if (mTypes[i] == other.mTypes[i]) {
                result.mTypes.push_back(mTypes[i]);
            } else {
                LOG_WARNING("Conflicting resource block types during merge: " << static_cast<int>(mTypes[i]) << " vs " << static_cast<int>(other.mTypes[i]) << ", using first");
                result.mTypes.push_back(mTypes[i]);
            }
        }
        return result;
    }

    PipelineSignature PipelineSignature::merge(const PipelineSignature &other) const
    {
        assert(mResultType == other.mInType);
        PipelineSignature result { other.mResultType, mInType, {}, {} };

        for (size_t i = 0; i < std::max(mResourceBlocks.size(), other.mResourceBlocks.size()); ++i) {
            if (i >= mResourceBlocks.size()) {
                result.mResourceBlocks.push_back(other.mResourceBlocks[i]);
            } else if (i >= other.mResourceBlocks.size()) {
                result.mResourceBlocks.push_back(mResourceBlocks[i]);
            } else {
                result.mResourceBlocks.push_back(mResourceBlocks[i].merge(other.mResourceBlocks[i]));
            }
        }

        for (size_t i = 0; i < std::max(mBufferSizes.size(), other.mBufferSizes.size()); ++i) {
            if (i >= mBufferSizes.size()) {
                result.mBufferSizes.push_back(other.mBufferSizes[i]);
            } else  {
                if (i < other.mBufferSizes.size() && other.mBufferSizes[i] != 0 && mBufferSizes[i] != 0 && mBufferSizes[i] != other.mBufferSizes[i])
                    LOG_WARNING("Conflicting resource block types during merge: " << mBufferSizes[i] << " vs " << other.mBufferSizes[i] << ", using first");
                result.mBufferSizes.push_back(mBufferSizes[i]);
            }
        }

        return result;
    }

    std::string ShaderObjectBase::name() const
    {
        return std::string { metadata().mPath.stem() } + ":" + entrypoint();
    }

    std::ostream &operator<<(std::ostream &out, const ShaderObjectPtr &p)
    {
        if (p)
            out << p->name();
        else
            out << "<null>";
        return out;
    }

    ShaderObjectBase::ShaderObjectBase(std::vector<ShaderObjectPtr> dependencies)
        : mDependencies(std::move(dependencies))
    {
    }

    void ShaderObjectBase::generate() const
    {
        Platform::Filesystem::Path p = metadata().mPath;

        if (p.isRelative()) {
            p = shaderCacheDirectory() / p;
        }

        bool needsToRegenerate = !Platform::Filesystem::exists(p);

        std::chrono::file_clock::time_point time = needsToRegenerate ? std::chrono::file_clock::time_point::min() : timestamp();

        for (const ShaderObjectPtr &dep : mDependencies) {
            dep->generate();
            needsToRegenerate |= time < dep->timestamp();
        }

        if (needsToRegenerate) {
            std::ofstream of { p };
            if (!of.is_open()) {
                LOG_ERROR("Failed to open shader file for writing: " << p);
                if (!Platform::Filesystem::exists(shaderCacheDirectory())) {
                    LOG_ERROR("note: shadercache folder missing");
                }
            }
            toHLSL(of);
        }
    }

    std::chrono::file_clock::time_point ShaderObjectBase::timestamp() const
    {
        Platform::Filesystem::Path p = metadata().mPath;

        if (p.isRelative()) {
            p = shaderCacheDirectory() / p;
        }

        return Platform::Filesystem::exists(p) ? Platform::Filesystem::fileInfo(p).mLastModified : std::chrono::file_clock::time_point::min();
    }

    std::chrono::file_clock::time_point ShaderObjectBase::chainTimestamp() const
    {
        std::chrono::file_clock::time_point acc = timestamp();

        for (const ShaderObjectPtr &dep : mDependencies) {
            acc = std::max(dep->chainTimestamp(), acc);
        }

        return acc;
    }

    ShaderObjectBase::operator ShaderObjectPtr()
    {
        return this;
    }

    ShaderObjectRef ShaderObjectBase::merge(ShaderObjectRef other)
    {
        return mDerivedShaders.try_emplace(&other, *this, other).first->second;
    }

    MergedShaderObject::MergedShaderObject(ShaderObjectRef first, ShaderObjectRef second)
        : ShaderObjectBase({ first, second })
    {
        mMetadata.mPath = first.entrypoint() + "_" + second.entrypoint() + ".hlsl";
        std::ranges::set_union(first.metadata().mIncludePaths, second.metadata().mIncludePaths, std::back_inserter(mMetadata.mIncludePaths));
    }

    std::string MergedShaderObject::entrypoint() const
    {
        return std::string { mMetadata.mPath.stem() };
    }

    const ShaderMetadata &MergedShaderObject::metadata() const
    {
        return mMetadata;
    }

    PipelineSignature MergedShaderObject::signature() const
    {
        return mDependencies[0]->signature().merge(mDependencies[1]->signature());
    }

    void MergedShaderObject::toHLSL(std::ostream &o) const
    {
        PipelineSignature signature = this->signature();

        for (const ShaderObjectPtr &dependency : mDependencies) {
            o << "#include \"" << dependency->metadata().mPath << "\"\n";
        }
        o << "\n";
        o << signature.mResultType << " " << entrypoint() << "(" << signature.mInType << " IN) {\n"
          << "    return " << mDependencies[1]->entrypoint() << "(" << mDependencies[0]->entrypoint() << "(IN));\n"
          << "}";
    }

    ResourceBlock MergedShaderObject::defaultResources(size_t index, RenderContext *context) const
    {
        if (ResourceBlock block = mDependencies[0]->defaultResources(index, context))
            return block;
        return mDependencies[1]->defaultResources(index, context);
    }

    static ShaderCache &shaderCacheInternal()
    {
        static ShaderCache sCache;
        return sCache;
    }

    const ShaderCache &shaderCache()
    {
        return shaderCacheInternal();
    }

    Platform::Filesystem::Path shaderCacheDirectory()
    {
        return Platform::Filesystem::shippingPath() / "shadercache";
    }

    void registerShader(std::string_view name, ShaderObjectRef object)
    {
        shaderCacheInternal().mShaders.try_emplace(std::string { name }, object);
    }

}
}