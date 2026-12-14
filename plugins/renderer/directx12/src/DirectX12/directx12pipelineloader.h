#pragma once

#include "Madgine/render/pipelineloader.h"
#include "Madgine/resources/resourceloader.h"

#include "util/directx12pipeline.h"

namespace Engine {
namespace Render {

    struct DirectX12PipelineInstance;

    struct MADGINE_DIRECTX12_EXPORT DirectX12PipelineLoader : Resources::VirtualResourceLoaderImpl<DirectX12PipelineLoader, DirectX12Pipeline, PipelineLoader> {
        DirectX12PipelineLoader();

        Threading::Task<bool> loadImpl(DirectX12Pipeline &program, const ResourceDataInfo &info);
        void unloadImpl(DirectX12Pipeline &program);
        Instance createInstance(InstanceConfiguration config) override;

        Threading::TaskQueue &loadingTaskQueue() const override;

        std::string_view extensionForTarget(std::string_view target, ShaderType type) override;        
    };
}
}