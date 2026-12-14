#pragma once

#include "Modules/threading/workgroupstorage.h"

#include "Madgine/resources/virtualresourceloader.h"

#include "pipeline.h"
#include "Madgine/renderloaders/shaderobject.h"

namespace Engine {
namespace Render {

    struct PipelineConfiguration {
        ShaderObjectPtr vs;
        ShaderObjectPtr ps;
    };

    struct InstanceConfiguration {
        std::vector<size_t> bufferSizes;
        bool depthChecking = true;
        bool depthWriting = true;
    };

    struct PipelineLoader;

    struct PipelineLoaderInterface : Resources::ResourceLoaderInterface<PipelineLoader, Pipeline, std::list<Placeholder<0>>, Threading::WorkGroupStorage> {
        using Base = Resources::ResourceLoaderInterface<PipelineLoader, Pipeline, std::list<Placeholder<0>>, Threading::WorkGroupStorage>;

        using Base::Base;

        struct Resource : Base::Resource {
            using Base::Resource::Resource;

            PipelineConfiguration mConfiguration;
        };
    };

    struct MADGINE_RENDER_EXPORT PipelineLoader : Resources::VirtualResourceLoaderBase<PipelineLoader, Pipeline, std::list<Placeholder<0>>, Threading::WorkGroupStorage, PipelineLoaderInterface> {

        using Base = Resources::VirtualResourceLoaderBase<PipelineLoader, Pipeline, std::list<Placeholder<0>>, Threading::WorkGroupStorage, PipelineLoaderInterface>;

        using Instance = std::unique_ptr<PipelineInstance>;

        struct MADGINE_RENDER_EXPORT Handle : Base::Handle {

            using Base::Handle::Handle;
            Handle(Base::Handle handle)
                : Base::Handle(std::move(handle))
            {
            }

            using Base::Handle::operator=;

            Threading::TaskFuture<bool> loadFromConfig(PipelineConfiguration config, PipelineLoader *loader = &PipelineLoader::getSingleton());
        };

        PipelineLoader();

        virtual Instance createInstance(InstanceConfiguration config) = 0;

        virtual std::string_view extensionForTarget(std::string_view target, ShaderType type) = 0;

        Threading::Task<Resources::BakeResult> bakeResources(std::vector<Platform::Filesystem::Path> &resourcesToBake, const Platform::Filesystem::Path &intermediateDir) override;

        using Base::get;
        static Resource *get(PipelineConfiguration config, PipelineLoader *loader = nullptr);        

        static Threading::Task<bool> generate(const Platform::Filesystem::Path &path, ShaderObjectRef object, std::string_view target, ShaderType type);

    private:
    };

}
}