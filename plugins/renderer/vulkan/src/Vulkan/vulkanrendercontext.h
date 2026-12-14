#pragma once

#include "Generic/allocator/bucket.h"
#include "Generic/allocator/bump.h"
#include "Generic/allocator/fixed.h"
#include "Generic/allocator/heap.h"
#include "Generic/allocator/tracked.h"

#include "Madgine/render/rendercontext.h"
#include "Madgine/render/rendercontextcollector.h"
#include "Madgine/renderloaders/shaderobject.h"
#include "Madgine/render/vertexformat.h"

#include "util/vulkancommandlist.h"
#include "util/vulkanheapallocator.h"
#include "util/vulkantexture.h"

namespace Engine {
namespace Render {

    struct QueueFamilyIndices {
        std::optional<uint32_t> graphicsFamily;

        bool isComplete()
        {
            return graphicsFamily.has_value();
        }
    };

    MADGINE_VULKAN_EXPORT VkDevice GetDevice();
    MADGINE_VULKAN_EXPORT VkInstance GetInstance();
    MADGINE_VULKAN_EXPORT VkPhysicalDevice GetPhysicalDevice();

    struct MADGINE_VULKAN_EXPORT VulkanRenderContext : public RenderContextComponent<VulkanRenderContext> {
        VulkanRenderContext(Threading::TaskQueue &queue);
        VulkanRenderContext(const VulkanRenderContext &) = delete;
        ~VulkanRenderContext();

        virtual std::unique_ptr<RenderTarget> createRenderWindow(Platform::Window::OSWindow *w, size_t samples) override;
        virtual std::unique_ptr<RenderTarget> createRenderTexture(const Math::Vector2i &size = { 1, 1 }, const RenderTextureConfig &config = {}) override;

        virtual bool beginFrame() override;
        virtual void endFrame() override;

        GPUPtr<void> allocateBufferImpl(size_t size, UsageHint hint = UsageHint::USAGE_DEFAULT) override;
        GPUPtr<Void[]> allocateBufferImpl(size_t elementSize, size_t count, UsageHint hint = UsageHint::USAGE_DEFAULT) override;
        Threading::ImmediateTask<bool> updateBufferImpl(GPUPtr<void> buffer, CallableView<void(void *)> write) override;
        Threading::ImmediateTask<bool> updateBufferImpl(GPUPtr<Void[]> buffer, CallableView<void(void *)> write) override;

        TexturePtr createTexture(TextureType type, TextureFormat format, Math::Vector2i size, const Memory::ByteBuffer &data) override;

        void setTextureSubData(const TexturePtr &tex, Math::Vector2i offset, Math::Vector2i size, const Memory::ByteBuffer &data) override;

        VkDescriptorSet allocateResourceBlock(const std::vector<std::variant<ConstTexturePtr, GPUPtr<void>, GPUPtr<Void[]>>> &textures);
        void freeResourceBlock(VkDescriptorSet descriptorSet);
        virtual UniqueResourceBlock createResourceBlock(std::vector<std::variant<ConstTexturePtr, GPUPtr<void>, GPUPtr<Void[]>>> textures) override;
        virtual void destroyResourceBlock(UniqueResourceBlock &block) override;

        VulkanCommandList fetchCommandList(std::string_view name, std::vector<VkSemaphore> waitSemaphores = {}, std::vector<VkSemaphore> signalSemaphores = {});
        RenderFuture ExecuteCommandList(NulledPtr<std::remove_pointer_t<VkCommandBuffer>> buffer, std::vector<VkSemaphore> waitSemaphores, std::vector<VkSemaphore> signalSemaphores, std::vector<Any> attachedResources);

        VkDescriptorSet fetchTempDescriptorSet();

        bool isFenceComplete(uint64_t fenceValue);

        virtual Threading::Task<void> unloadAllResources() override;

        virtual bool supportsMultisampling() const override;

        static VulkanRenderContext &getSingleton();

        void createPipelineLayout();
        VkPipelineLayout fetchLayout(const PipelineSignature &signature);
        VkDescriptorSetLayout fetchSetLayout(const ResourceBlockSignature &signature);

        static std::pair<std::vector<VkVertexInputBindingDescription>, std::vector<VkVertexInputAttributeDescription>> createVertexLayout(VertexFormat format);

        size_t tempAllocatorMemoryQuota() const;

        VkQueue mGraphicsQueue;

        QueueFamilyIndices mIndices;

        VulkanPtr<VkSemaphore, &vkDestroySemaphore> mSemaphore;
        uint64_t mLastCompletedFenceValue = 5;
        uint64_t mNextFenceValue;

        VulkanPtr<VkDescriptorPool, &vkDestroyDescriptorPool> mDescriptorPool;
        VulkanPtr<VkCommandPool, &vkDestroyCommandPool> mCommandPool;

        std::vector<std::tuple<uint64_t, VkCommandBuffer, std::vector<Any>>> mBufferPool;
        std::vector<std::tuple<uint64_t, VkDescriptorSet>> mTempDescriptorPool;

        VulkanPtr<VkDescriptorSetLayout, &vkDestroyDescriptorSetLayout> mUBODescriptorSetLayout;
        VulkanPtr<VkDescriptorSetLayout, &vkDestroyDescriptorSetLayout> mHeapDescriptorSetLayout;
        VulkanPtr<VkDescriptorSetLayout, &vkDestroyDescriptorSetLayout> mTempBufferDescriptorSetLayout;
        VulkanPtr<VkDescriptorSetLayout, &vkDestroyDescriptorSetLayout> mSamplerDescriptorSetLayout;
        std::map<ResourceBlockSignature, VulkanPtr<VkDescriptorSetLayout, &vkDestroyDescriptorSetLayout>> mResourceBlockDescriptorSetLayouts;
        std::map<PipelineSignature, VulkanPtr<VkPipelineLayout, &vkDestroyPipelineLayout>> mPipelineLayouts;

        VulkanPtr<VkSampler, &vkDestroySampler> mSamplers[2];
        VkDescriptorSet mSamplerDescriptorSet;

        VulkanMappedHeapAllocator mUploadHeap;
        Memory::BucketAllocator<Memory::HeapAllocator<VulkanMappedHeapAllocator &>, 16, 64, 16> mUploadAllocator;

        VulkanHeapAllocator mBufferMemoryHeap;
        Memory::LogBucketAllocator<Memory::HeapAllocator<VulkanHeapAllocator &>, 64, 4096, 4> mBufferAllocator;

        VulkanMappedHeapAllocator mTempMemoryHeap;
        Memory::TrackedAllocator<Memory::BumpAllocator<Memory::FixedAllocator<VulkanMappedHeapAllocator &>>> mTempAllocator;

        GPUPtr<ConstantValues> mConstantBuffer;
        std::shared_ptr<VulkanTexture> mDefaultTexture;
    };

    QueueFamilyIndices findQueueFamilies(VkPhysicalDevice device);

}
}