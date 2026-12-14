#pragma once

#include "Madgine/render/pipelineinstance.h"

#include "../openglpipelineloader.h"

namespace Engine {
namespace Render {

    struct MADGINE_OPENGL_EXPORT OpenGLPipelineInstance : PipelineInstance {

        OpenGLPipelineInstance(const InstanceConfiguration &config);

        bool bind(VertexFormat format, size_t offset = 0) const;

        Memory::WritableByteBuffer mapParameters(size_t index) override;
        Memory::WritableByteBuffer mapTempBuffer(size_t elementSize, size_t count) const override;

        void bindMesh(RenderTarget *target, const GPUMeshData &mesh) const override;
        Memory::WritableByteBuffer mapVertices(RenderTarget *target, VertexFormat format, size_t count) const override;
        Memory::TypedByteBuffer<uint32_t> mapIndices(RenderTarget *target, size_t count) const override;
        void setGroupSize(size_t groupSize) const override;

        void render(RenderTarget *target, const Pipeline &pipeline, std::initializer_list<ResourceBlock> resources) const override;
        void renderRange(RenderTarget *target, size_t elementCount, const Pipeline &pipeline, std::initializer_list<ResourceBlock> resources, size_t vertexOffset, IndexType<size_t> indexOffset = {}) const override;
        void renderInstanced(RenderTarget *target, size_t count, const Pipeline &pipeline, std::initializer_list<ResourceBlock> resources) const override;

        void bindResources(std::initializer_list<ResourceBlock> resources) const;

        std::vector<size_t> mConstantBufferSizes;
        bool mDepthChecking;
        bool mDepthWriting;
        mutable GLenum mMode;
        mutable bool mHasIndices = false;
        mutable GLsizei mElementCount;
        mutable uintptr_t mIndexOffset = 0;

#if OPENGL_ES && OPENGL_ES < 32
        mutable GLuint mBuffer;
        mutable size_t mStride;
        mutable uintptr_t mBufferOffset;
#    if OPENGL_ES < 31
        mutable VertexFormat mFormat;
#    endif
#endif
    };

}
}