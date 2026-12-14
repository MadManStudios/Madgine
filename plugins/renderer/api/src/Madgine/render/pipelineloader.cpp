#include "../renderlib.h"

#include "pipelineloader.h"

#include "Platform/filesystem/fsapi.h"
#include "Platform/process/processapi.h"

#include "Modules/threading/taskqueue.h"

#include "Madgine/cli/parameter.h"
#include "Madgine/root/root.h"

#include "Meta/reflect/metatable_impl.h"
#include "Meta/serialize/serializetable_impl.h"
#include "Meta/type/storageops_impl.h"

METATABLE_BEGIN(Engine::Render::PipelineInstance)
METATABLE_END(Engine::Render::PipelineInstance)

VIRTUALRESOURCELOADERBASE(Engine::Render::PipelineLoader)

namespace Engine {
namespace Render {

    Core::Parameter<std::string> shadergenTarget { { "--shadergen-target" }, "", "Specifies the target format for shader code generation during resource baking." };

#ifdef SHADERGEN_LOCATION
    Core::Parameter<Platform::Filesystem::Path> shaderGenPath { { "--shadergen" }, SHADERGEN_LOCATION, "Overwrite ShaderGen location." };
#endif

    PipelineLoader::PipelineLoader()
        : Base(std::vector<std::string> {})
    {
    }

    Threading::Task<Resources::BakeResult> PipelineLoader::bakeResources(std::vector<Platform::Filesystem::Path> &resourcesToBake, const Platform::Filesystem::Path &intermediateDir)
    {
        Resources::BakeResult result = Resources::BakeResult::SUCCESS;

        Platform::Filesystem::createDirectories(shaderCacheDirectory());

        for (const auto &[name, object] : shaderCache().mShaders) {

            Platform::Filesystem::Path p = intermediateDir.parentPath() / "shadercache" / (name + std::string { extensionForTarget(shadergenTarget, ShaderType::PixelShader) });

            if (!co_await generate(p, object, shadergenTarget, ShaderType::PixelShader)) {
                result = Resources::BakeResult::UNKNOWN_ERROR;
            }
        }

        co_return result;
    }

    Threading::TaskFuture<bool> PipelineLoader::Handle::loadFromConfig(PipelineConfiguration config, PipelineLoader *loader)
    {
        *this = PipelineLoader::get(config, loader);
        return loadingTask();
    }

    PipelineLoader::Resource *PipelineLoader::get(PipelineConfiguration config, PipelineLoader *loader)
    {
        std::string name;
        if (config.vs)
            name += config.vs->name();
        name += "__";
        if (config.ps)
            name += config.ps->name();

        Resource *res = getOrCreateManual(name, {}, {}, loader);
        res->mConfiguration = std::move(config);
        return res;
    }

    Threading::Task<bool> PipelineLoader::generate(const Platform::Filesystem::Path &path, ShaderObjectRef object, std::string_view target, ShaderType type)
    {
        bool exists = Platform::Filesystem::exists(path);
#ifdef SHADERGEN_LOCATION

        if (!exists || Platform::Filesystem::fileInfo(path).mLastModified < object.chainTimestamp()) {
            object.generate();

            Platform::Filesystem::Path p = object.metadata().mPath;
            if (p.isRelative()) {
                p = shaderCacheDirectory() / p;
            }

            std::vector<std::string> commandLine = {
                p,
                path.parentPath().str(),
                "-" + std::string { target },
                "-T",
                type == ShaderType::VertexShader ? "vs_6_2" : "ps_6_2",
                "-E",
                object.entrypoint()
            };

            if (Core::Root::getSingleton().debug()) {
                commandLine.push_back("-g");
            }

            for (const std::string &include : object.metadata().mIncludePaths) {
                commandLine.push_back("-I");
                commandLine.push_back(include);
            }

            auto resultStorage = co_await Platform::Process::runAsync(*shaderGenPath, commandLine, 20s);

            if (!resultStorage.is_value()) {
                if (resultStorage.is_error()) {
                    LOG_ERROR("Running ShaderGen for " << object.name() << " failed: " << std::move(resultStorage).error().mError);
                } else {
                    LOG_ERROR("Running ShaderGen for " << object.name() << " cancelled");
                }
                co_return false;
            }

            auto [result, stdOut, stdErr] = std::move(resultStorage).value();
            if (result != 0) {
                LOG_FATAL("ShaderGen failed with:\n"
                    << stdErr);
                co_return false;
            }
            co_return true;
        }
#endif
        co_return exists;
    }

}
}