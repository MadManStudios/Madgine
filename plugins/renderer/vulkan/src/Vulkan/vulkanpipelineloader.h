#pragma once

#include "Madgine/render/pipelineloader.h"
#include "Madgine/resources/resourceloader.h"

#include "util/vulkanpipeline.h"

namespace Engine {
namespace Render {

    struct VulkanPipelineInstance;

    struct MADGINE_VULKAN_EXPORT VulkanPipelineLoader : Resources::VirtualResourceLoaderImpl<VulkanPipelineLoader, VulkanPipeline, PipelineLoader> {
        VulkanPipelineLoader();

        Threading::Task<bool> loadImpl(VulkanPipeline &program, const ResourceDataInfo &info);
        void unloadImpl(VulkanPipeline &program);
        Instance createInstance(InstanceConfiguration config) override;

        virtual Threading::TaskQueue &loadingTaskQueue() const override;

        std::string_view extensionForTarget(std::string_view target, ShaderType type) override;
    };
}
}