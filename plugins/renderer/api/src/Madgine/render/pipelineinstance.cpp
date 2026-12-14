#include "../renderlib.h"

#include "pipelineinstance.h"

#include "Madgine/renderloaders/gpumeshloader.h"

namespace Engine {
namespace Render {

    void PipelineInstance::renderQuad(RenderTarget *target, const Pipeline &pipeline, std::initializer_list<ResourceBlock> resources) const
    {
        if (!GPUMeshLoader::getSingleton().mQuad)
            GPUMeshLoader::getSingleton().mQuad.load("quad");
        if (GPUMeshLoader::getSingleton().mQuad.available()) {
            bindMesh(target, *GPUMeshLoader::getSingleton().mQuad);
            render(target, pipeline, std::move(resources));
        }
    }

}
}

