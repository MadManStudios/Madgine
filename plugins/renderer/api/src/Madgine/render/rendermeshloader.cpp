#include "../renderlib.h"

#include "rendermeshloader.h"

#include "Madgine/renderloaders/meshdata.h"

#include "Meta/reflect/metatable_impl.h"
#include "Meta/serialize/serializetable_impl.h"

#include "rendercontext.h"

VIRTUALRESOURCELOADERIMPL(Engine::Render::RenderMeshLoader, Engine::Render::GPUMeshLoader);

namespace Engine {
namespace Render {

    RenderMeshLoader::RenderMeshLoader()
    {
        getOrCreateManual("quad", {}, {}, this);
        getOrCreateManual("Cube", {}, {}, this);
        getOrCreateManual("Plane", {}, {}, this);
    }

    Threading::Task<bool> RenderMeshLoader::generate(GPUMeshData &data, const MeshData &mesh)
    {
        data.mVertices = RenderContext::getSingleton().allocateBuffer<Void[]>(mesh.mVertices.mSize);

        co_await RenderContext::getSingleton().updateBuffer(data.mVertices, [&](auto &vertices) {
            std::memcpy(vertices, mesh.mVertices.begin(), mesh.mVertices.mSize);
        });

        if (!mesh.mIndices.empty()) {
            data.mIndices = RenderContext::getSingleton().allocateBuffer<uint32_t[]>(mesh.mIndices.size(), UsageHint::USAGE_INDEX);
            co_await RenderContext::getSingleton().updateBuffer(data.mIndices, [&](auto &indices) {
                std::ranges::copy(mesh.mIndices, indices);
            });
        }

        if (!co_await GPUMeshLoader::generate(data, mesh))
            co_return false;

        co_return true;
    }

    void RenderMeshLoader::reset(GPUMeshData &data)
    {
        data.mVertices = {};
        data.mIndices = {};
        GPUMeshLoader::reset(data);
    }

    Threading::TaskQueue &RenderMeshLoader::loadingTaskQueue() const
    {
        return RenderContext::renderQueue();
    }

}
}
