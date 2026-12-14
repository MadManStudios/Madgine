#pragma once

#include "Generic/bytebuffer.h"

#include "Madgine/render/vertexformat.h"

#include "Madgine/renderloaders/shaderobject.h"

namespace Engine {
namespace Render {

    struct GPUMeshData;
    struct RenderTarget;
    struct ResourceBlock;

    struct MADGINE_RENDER_EXPORT PipelineInstance {
        PipelineInstance(const InstanceConfiguration &config)
        {
        }
        PipelineInstance(const PipelineInstance &) = delete;
        virtual ~PipelineInstance() = default;

        PipelineInstance &operator=(const PipelineInstance &) = delete;

        virtual Memory::WritableByteBuffer mapParameters(size_t index) = 0;
        template <typename T>
        Memory::TypedByteBuffer<T> mapParameters(size_t index)
        {
            return mapParameters(index).cast<T>();
        }

        virtual Memory::WritableByteBuffer mapTempBuffer(size_t elementSize, size_t count) const = 0;
        template <typename T>
            requires std::is_unbounded_array_v<T>
        Memory::TypedByteBuffer<T> mapTempBuffer(size_t count)
        {
            return mapTempBuffer(sizeof(std::remove_extent_t<T>), count).cast<T>();
        }

        virtual void bindMesh(RenderTarget *target, const GPUMeshData &mesh) const = 0;

        virtual Memory::TypedByteBuffer<uint32_t> mapIndices(RenderTarget *target, size_t count) const = 0;
        virtual Memory::WritableByteBuffer mapVertices(RenderTarget *target, VertexFormat format, size_t count) const = 0;
        template <typename T>
            requires std::is_unbounded_array_v<T>
        Memory::TypedByteBuffer<T> mapVertices(RenderTarget *target, size_t count)
        {
            return mapVertices(target, type_holder<std::remove_extent_t<T>>, count).template cast<T>();
        }
        virtual void setGroupSize(size_t groupSize) const = 0;

        virtual void render(RenderTarget *target, const Pipeline &pipeline, std::initializer_list<ResourceBlock> resources) const = 0;
        virtual void renderRange(RenderTarget *target, size_t elementCount, const Pipeline &pipeline, std::initializer_list<ResourceBlock> resources, size_t vertexOffset, IndexType<size_t> indexOffset = {}) const = 0;
        virtual void renderInstanced(RenderTarget *target, size_t count, const Pipeline &pipeline, std::initializer_list<ResourceBlock> resources) const = 0;

        void renderQuad(RenderTarget *target, const Pipeline &pipeline, std::initializer_list<ResourceBlock> resources) const;
    };

}
}