#pragma once

#include "Madgine/resources/resourceloader.h"

#include "meshdata.h"

namespace Engine {
namespace Render {

    struct MADGINE_RENDERLOADERS_EXPORT MeshLoader : Resources::ResourceLoader<MeshLoader, MeshData> {

        using Base = ResourceLoader<MeshLoader, MeshData>;

        MeshLoader();

        Threading::Task<bool> loadImpl(MeshData &data, const ResourceDataInfo &info);
        Threading::Task<void> unloadImpl(MeshData &data);
    };

}
}