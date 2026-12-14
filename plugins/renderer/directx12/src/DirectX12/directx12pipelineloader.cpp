#include "directx12lib.h"

#include "directx12pipelineloader.h"

#include "Madgine/render/pipelineinstance.h"

#include "Meta/reflect/metatable_impl.h"
#include "Meta/serialize/serializetable_impl.h"

#include "directx12pixelshaderloader.h"
#include "directx12rendercontext.h"
#include "util/directx12pipelineinstance.h"

VIRTUALRESOURCELOADERIMPL(Engine::Render::DirectX12PipelineLoader, Engine::Render::PipelineLoader);

namespace Engine {
namespace Render {

    DirectX12PipelineLoader::DirectX12PipelineLoader()
    {
    }

    Threading::Task<bool> DirectX12PipelineLoader::loadImpl(DirectX12Pipeline &pipeline, const ResourceDataInfo &info)
    {
        const PipelineConfiguration &config = info.resource()->mConfiguration;

        pipeline.setName(info.resource()->name());
        DirectX12VertexShaderLoader::Handle vertexShader;
        PipelineSignature signature = config.vs->signature();
        if (!co_await vertexShader.load(config.vs)) {
            LOG_ERROR("Failed to load VS '" << config.vs << "'!");
            co_return false;
        }
        DirectX12PixelShaderLoader::Handle pixelShader;
        if (config.ps) {
            signature = signature.merge(config.ps->signature());
        }
        if (config.ps && !co_await pixelShader.load(config.ps)) {
            LOG_ERROR("Failed to load PS '" << config.ps << "'!");
            co_return false;
        }
        co_return pipeline.link(std::move(signature), std::move(vertexShader), std::move(pixelShader));        
    }

    void DirectX12PipelineLoader::unloadImpl(DirectX12Pipeline &pipeline)
    {
        pipeline.reset();
    }

    PipelineLoader::Instance DirectX12PipelineLoader::createInstance(InstanceConfiguration config)
    {
        return std::make_unique<DirectX12PipelineInstance>(config);
    }

    Threading::TaskQueue &DirectX12PipelineLoader::loadingTaskQueue() const
    {
        return DirectX12RenderContext::renderQueue();
    }

    std::string_view DirectX12PipelineLoader::extensionForTarget(std::string_view target, ShaderType type)
    {
        return type == ShaderType::VertexShader ? ".vs_hlsl" : ".ps_hlsl";
    }

}
}
