#pragma once

#include "Madgine/render/pipelineinstance.h"

#include "../vulkanpipelineloader.h"

namespace Engine {
namespace Render {

    struct MADGINE_VULKAN_EXPORT VulkanPipelineInstance : PipelineInstance {

        VulkanPipelineInstance(const InstanceConfiguration &config);
        ~VulkanPipelineInstance();

        bool bind(VkCommandBuffer commandList, VertexFormat format, size_t groupSize, const Pipeline &pipeline, size_t samples, VkRenderPass renderpass, std::initializer_list<ResourceBlock> resources) const;

        virtual Memory::WritableByteBuffer mapParameters(size_t index) override;
        virtual Memory::WritableByteBuffer mapTempBuffer(size_t elementSize, size_t count) const override;

        virtual void bindMesh(RenderTarget *target, const GPUMeshData &mesh) const override;
        virtual Memory::WritableByteBuffer mapVertices(RenderTarget *target, VertexFormat format, size_t count) const override;
        virtual Memory::TypedByteBuffer<uint32_t> mapIndices(RenderTarget *target, size_t count) const override;
        virtual void setGroupSize(size_t groupSize) const override;

        void render(RenderTarget *target, const Pipeline &pipeline, std::initializer_list<ResourceBlock> resources) const override;
        void renderRange(RenderTarget *target, size_t elementCount, const Pipeline &pipeline, std::initializer_list<ResourceBlock> resources, size_t vertexOffset, IndexType<size_t> indexOffset = {}) const override;
        void renderInstanced(RenderTarget *target, size_t count, const Pipeline &pipeline, std::initializer_list<ResourceBlock> resources) const override;

    private:
        std::vector<size_t> mConstantBufferSizes;
        std::vector<uint32_t> mConstantGPUBufferOffsets;
        mutable VkDescriptorSet mTempDescriptor = nullptr;

        bool mDepthChecking;
        bool mDepthWriting;

        VkDescriptorSet mUboDescriptorSet;

        mutable bool mHasIndices = false;
        mutable uint32_t mElementCount;
        mutable VertexFormat mFormat;
        mutable size_t mGroupSize;
    };

}
}