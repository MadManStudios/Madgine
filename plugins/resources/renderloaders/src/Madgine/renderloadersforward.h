#pragma once

namespace Engine {
namespace Render {
    struct GPUMeshData;
    struct MeshData;

    struct RenderContext;

    struct ShaderObjectBase;

    enum ShaderType {
        VertexShader,
        PixelShader
    };

    struct PipelineInstance;
    struct InstanceConfiguration;

}
}