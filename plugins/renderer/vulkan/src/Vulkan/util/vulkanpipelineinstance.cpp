#include "../vulkanlib.h"

#include "vulkanpipelineinstance.h"

#include "Madgine/renderloaders/gpumeshdata.h"

#include "../vulkanrendercontext.h"
#include "../vulkanrendertarget.h"

namespace Engine {
namespace Render {

    VulkanPipelineInstance::VulkanPipelineInstance(const InstanceConfiguration &config)
        : PipelineInstance(config)        
        , mConstantBufferSizes(config.bufferSizes)
        , mDepthChecking(config.depthChecking)
        , mDepthWriting(config.depthWriting)
    {
        mConstantGPUBufferOffsets.resize(3);

        VulkanRenderContext &context = VulkanRenderContext::getSingleton();

        VkDescriptorSetAllocateInfo allocInfo {};
        allocInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
        allocInfo.descriptorPool = context.mDescriptorPool;
        allocInfo.descriptorSetCount = 1;
        allocInfo.pSetLayouts = &std::as_const(context.mUBODescriptorSetLayout);
        VkResult result = vkAllocateDescriptorSets(GetDevice(), &allocInfo, &mUboDescriptorSet);
        VK_CHECK(result);

        VkDebugUtilsObjectNameInfoEXT nameInfo {};
        nameInfo.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_OBJECT_NAME_INFO_EXT;
        nameInfo.objectType = VK_OBJECT_TYPE_DESCRIPTOR_SET;
        nameInfo.objectHandle = reinterpret_cast<uintptr_t>(mUboDescriptorSet);
        nameInfo.pObjectName = "Pipeline UBO Set";
        result = vkSetDebugUtilsObjectNameEXT(GetDevice(), &nameInfo);
        VK_CHECK(result);

        context.mTempAllocator.allocate(1);
        Memory::Block block = context.mTempAllocator.parent().parent().getBlock();
        VkBuffer buffer = context.mTempMemoryHeap.resolve(block.mAddress).first;

        for (size_t i = 0; i < std::min(config.bufferSizes.size(), size_t { 3 }); ++i) {
            if (config.bufferSizes[i] == 0)
                continue;
            VkDescriptorBufferInfo bufferInfo {};
            bufferInfo.buffer = buffer;
            bufferInfo.offset = 0;
            bufferInfo.range = config.bufferSizes[i];

            VkWriteDescriptorSet descriptorWrite {};
            descriptorWrite.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
            descriptorWrite.dstSet = mUboDescriptorSet;
            descriptorWrite.dstBinding = i;
            descriptorWrite.dstArrayElement = 0;

            descriptorWrite.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC;
            descriptorWrite.descriptorCount = 1;

            descriptorWrite.pBufferInfo = &bufferInfo;
            descriptorWrite.pImageInfo = nullptr; // Optional
            descriptorWrite.pTexelBufferView = nullptr; // Optional

            vkUpdateDescriptorSets(GetDevice(), 1, &descriptorWrite, 0, nullptr);
        }
    }

    VulkanPipelineInstance::~VulkanPipelineInstance()
    {
        VkResult result = vkFreeDescriptorSets(GetDevice(), VulkanRenderContext::getSingleton().mDescriptorPool, 1, &mUboDescriptorSet);
        VK_CHECK(result);
    }

    bool VulkanPipelineInstance::bind(VkCommandBuffer commandList, VertexFormat format, size_t groupSize, const Pipeline &_pipeline, size_t samples, VkRenderPass renderpass, std::initializer_list<ResourceBlock> resources) const
    {
        const VulkanPipeline &vkPipeline = static_cast<const VulkanPipeline &>(_pipeline);

        VkPipeline pipeline = vkPipeline.get(format, groupSize, samples, renderpass, mDepthChecking, mDepthWriting);
        if (!pipeline)
            return false;

        VkPipelineLayout layout = vkPipeline.layout();

        vkCmdBindPipeline(commandList, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);

        vkCmdBindDescriptorSets(commandList, VK_PIPELINE_BIND_POINT_GRAPHICS, layout, 3, 1, &VulkanRenderContext::getSingleton().mSamplerDescriptorSet, 0, nullptr);

        vkCmdBindDescriptorSets(commandList, VK_PIPELINE_BIND_POINT_GRAPHICS, layout, 0, 1, &mUboDescriptorSet, mConstantGPUBufferOffsets.size(), mConstantGPUBufferOffsets.data());

        if (mTempDescriptor)
            vkCmdBindDescriptorSets(commandList, VK_PIPELINE_BIND_POINT_GRAPHICS, layout, 2, 1, &mTempDescriptor, 0, nullptr);

        VkDescriptorSet set[20];
        assert(resources.size() < 20);

        std::ranges::transform(resources, set, [](ResourceBlock block) {
            VulkanResourceBlock<1> *resBlock = block;
            return resBlock->mHandle;
        });

        vkCmdBindDescriptorSets(commandList, VK_PIPELINE_BIND_POINT_GRAPHICS, layout, 4, resources.size(), set, 0, nullptr);

        return true;
    }

    Memory::WritableByteBuffer VulkanPipelineInstance::mapParameters(size_t index)
    {
        Memory::Block block = VulkanRenderContext::getSingleton().mTempAllocator.allocate(mConstantBufferSizes[index], 256);
        mConstantGPUBufferOffsets[index] = VulkanRenderContext::getSingleton().mTempMemoryHeap.resolve(block.mAddress).second;

        return { block.mAddress, block.mSize };
    }

    void VulkanPipelineInstance::render(RenderTarget *_target, const Pipeline &pipeline, std::initializer_list<ResourceBlock> resources) const
    {
        VulkanRenderTarget *target = static_cast<VulkanRenderTarget *>(_target);
        VkCommandBuffer commandList = target->mCommandList;

        if (!bind(commandList, mFormat, mGroupSize, pipeline, target->samples(), target->mRenderPass, std::move(resources)))
            return;

        if (mHasIndices) {
            vkCmdDrawIndexed(commandList, mElementCount, 1, 0, 0, 0);
        } else {
            vkCmdDraw(commandList, mElementCount, 1, 0, 0);
        }

        mHasIndices = false;
    }

    void VulkanPipelineInstance::renderRange(RenderTarget *_target, size_t elementCount, const Pipeline &pipeline, std::initializer_list<ResourceBlock> resources, size_t vertexOffset, IndexType<size_t> indexOffset) const
    {
        VulkanRenderTarget *target = static_cast<VulkanRenderTarget *>(_target);
        VkCommandBuffer commandList = target->mCommandList;

        if (!bind(commandList, mFormat, mGroupSize, pipeline, target->samples(), target->mRenderPass, std::move(resources)))
            return;

        if (mHasIndices) {
            assert(indexOffset);
            vkCmdDrawIndexed(commandList, elementCount, 1, indexOffset, vertexOffset, 0);
        } else {
            vkCmdDraw(commandList, elementCount, 1, vertexOffset, 0);
        }
    }

    void VulkanPipelineInstance::renderInstanced(RenderTarget *_target, size_t count, const Pipeline &pipeline, std::initializer_list<ResourceBlock> resources) const
    {
        VulkanRenderTarget *target = static_cast<VulkanRenderTarget *>(_target);
        VkCommandBuffer commandList = target->mCommandList;

        if (!bind(commandList, mFormat, mGroupSize, pipeline, target->samples(), target->mRenderPass, std::move(resources)))
            return;

        if (mHasIndices) {
            vkCmdDrawIndexed(commandList, mElementCount, count, 0, 0, 0);
        } else {
            vkCmdDraw(commandList, mElementCount, count, 0, 0);
        }

        mHasIndices = false;
    }

    Memory::WritableByteBuffer VulkanPipelineInstance::mapTempBuffer(size_t elementSize, size_t count) const
    {
        size_t size = elementSize * count;

        VkDescriptorSet set = VulkanRenderContext::getSingleton().fetchTempDescriptorSet();

        Memory::Block block = VulkanRenderContext::getSingleton().mTempAllocator.allocate(size, 256);
        auto [buffer, offset] = VulkanRenderContext::getSingleton().mTempMemoryHeap.resolve(block.mAddress);

        VkDescriptorBufferInfo bufferInfo {};
        bufferInfo.buffer = buffer;
        bufferInfo.offset = offset;
        bufferInfo.range = size;

        VkWriteDescriptorSet descriptorWrite {};
        descriptorWrite.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        descriptorWrite.dstSet = set;
        descriptorWrite.dstBinding = 0;
        descriptorWrite.dstArrayElement = 0;

        descriptorWrite.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        descriptorWrite.descriptorCount = 1;

        descriptorWrite.pBufferInfo = &bufferInfo;
        descriptorWrite.pImageInfo = nullptr; // Optional
        descriptorWrite.pTexelBufferView = nullptr; // Optional

        vkUpdateDescriptorSets(GetDevice(), 1, &descriptorWrite, 0, nullptr);

        mTempDescriptor = set;

        return { block.mAddress, block.mSize };
    }

    void VulkanPipelineInstance::bindMesh(RenderTarget *_target, const GPUMeshData &mesh) const
    {
        VulkanRenderTarget *target = static_cast<VulkanRenderTarget *>(_target);
        VkCommandBuffer commandList = static_cast<VulkanRenderTarget *>(target)->mCommandList;

        mFormat = mesh.mFormat;
        mGroupSize = mesh.mGroupSize;

        auto [buffer, memory, offset] = VulkanRenderContext::getSingleton().mBufferMemoryHeap.resolve(mesh.mVertices.get());
        VkDeviceSize vOffset = offset;
        vkCmdBindVertexBuffers(commandList, 0, 1, &buffer, &vOffset);

        auto [constantBuffer, constantMemory, constantOffset] = VulkanRenderContext::getSingleton().mBufferMemoryHeap.resolve(VulkanRenderContext::getSingleton().mConstantBuffer.get());
        vOffset = constantOffset;
        vkCmdBindVertexBuffers(commandList, 2, 1, &constantBuffer, &vOffset);

        if (mesh.mIndices) {
            auto [buffer, memory, offset] = VulkanRenderContext::getSingleton().mBufferMemoryHeap.resolve(mesh.mIndices.get());
            vkCmdBindIndexBuffer(commandList, buffer, offset, VK_INDEX_TYPE_UINT32);
            mHasIndices = true;
        } else {
            mHasIndices = false;
        }

        mElementCount = mesh.mElementCount;
    }

    Memory::WritableByteBuffer VulkanPipelineInstance::mapVertices(RenderTarget *_target, VertexFormat format, size_t count) const
    {
        VulkanRenderTarget *target = static_cast<VulkanRenderTarget *>(_target);
        VkCommandBuffer commandList = target->mCommandList;

        Memory::Block block = VulkanRenderContext::getSingleton().mTempAllocator.allocate(format.stride() * count);
        auto [buffer, offset] = VulkanRenderContext::getSingleton().mTempMemoryHeap.resolve(block.mAddress);
        VkDeviceSize vOffset = offset;

        vkCmdBindVertexBuffers(commandList, 0, 1, &buffer, &vOffset);

        auto [constantBuffer, constantMemory, constantOffset] = VulkanRenderContext::getSingleton().mBufferMemoryHeap.resolve(VulkanRenderContext::getSingleton().mConstantBuffer.get());
        vOffset = constantOffset;
        vkCmdBindVertexBuffers(commandList, 2, 1, &constantBuffer, &vOffset);

        mFormat = format;
        mElementCount = count;

        return { block.mAddress, block.mSize };
    }

    Memory::TypedByteBuffer<uint32_t> VulkanPipelineInstance::mapIndices(RenderTarget *_target, size_t count) const
    {
        VulkanRenderTarget *target = static_cast<VulkanRenderTarget *>(_target);

        Memory::Block block = VulkanRenderContext::getSingleton().mTempAllocator.allocate(sizeof(uint32_t) * count);
        auto [buffer, offset] = VulkanRenderContext::getSingleton().mTempMemoryHeap.resolve(block.mAddress);

        vkCmdBindIndexBuffer(target->mCommandList, buffer, offset, VK_INDEX_TYPE_UINT32);

        mHasIndices = true;
        mElementCount = count;

        return { static_cast<uint32_t *>(block.mAddress), block.mSize };
    }

    void VulkanPipelineInstance::setGroupSize(size_t groupSize) const
    {
        mGroupSize = groupSize;
    }

}
}