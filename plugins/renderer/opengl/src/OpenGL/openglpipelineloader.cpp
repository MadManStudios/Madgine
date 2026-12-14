#include "opengllib.h"

#include "openglpipelineloader.h"

#include "Madgine/render/pipelineinstance.h"

#include "Meta/reflect/metatable_impl.h"
#include "Meta/serialize/serializetable_impl.h"

#include "openglrendercontext.h"
#include "openglshaderloader.h"
#include "util/openglpipelineinstance.h"

VIRTUALRESOURCELOADERIMPL(Engine::Render::OpenGLPipelineLoader, Engine::Render::PipelineLoader);

namespace Engine {
namespace Render {

    OpenGLPipelineLoader::OpenGLPipelineLoader()
    {
    }

    Threading::Task<bool> OpenGLPipelineLoader::loadImpl(OpenGLPipeline &pipeline, const ResourceDataInfo &info)
    {
        const PipelineConfiguration &config = info.resource()->mConfiguration;

        OpenGLShaderLoader::Handle vertexShader;
        if (!co_await vertexShader.load(config.vs, VertexShader)) {
            LOG_ERROR("Failed to load VS '" << config.vs << "'!");
            co_return false;
        }

        OpenGLShaderLoader::Handle pixelShader;
        if (config.ps && !co_await pixelShader.load(config.ps, PixelShader)) {
            LOG_ERROR("Failed to load PS '" << config.ps << "'!");
            co_return false;
        }

        if (!pipeline.link(std::move(vertexShader), std::move(pixelShader))) {
            LOG_ERROR("Failed to link Program '" << config.vs << "|" << config.ps
                                                 << "'!");
            co_return false;
        }

        co_return true;
    }

    void OpenGLPipelineLoader::unloadImpl(OpenGLPipeline &pipeline)
    {
        pipeline.reset();
    }

    PipelineLoader::Instance OpenGLPipelineLoader::createInstance(InstanceConfiguration config)
    {
        return std::make_unique<OpenGLPipelineInstance>(config);
    }

    Threading::TaskQueue &OpenGLPipelineLoader::loadingTaskQueue() const
    {
        return OpenGLRenderContext::renderQueue();
    }

    std::string_view OpenGLPipelineLoader::extensionForTarget(std::string_view target, ShaderType type)
    {
        return target == "GLSLES" ? ".glsl_es" : ".glsl";
    }

}
}
