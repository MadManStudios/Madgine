#pragma once

#include "Madgine/render/pipelineinstance.h"

#include "../directx12pipelineloader.h"

namespace Engine {
namespace Render {

    struct MADGINE_DIRECTX12_EXPORT DirectX12PipelineInstance : PipelineInstance {

        DirectX12PipelineInstance(const InstanceConfiguration &config);

        bool bind(DirectX12RenderTarget *target, VertexFormat vertexFormat, size_t groupSize, const DirectX12Pipeline &pipeline, std::initializer_list<ResourceBlock> resources) const;        

        Memory::WritableByteBuffer mapParameters(size_t index) override;
        Memory::WritableByteBuffer mapTempBuffer(size_t elementSize, size_t count) const override;

        void bindMesh(RenderTarget *target, const GPUMeshData &mesh) const override;
        Memory::WritableByteBuffer mapVertices(RenderTarget *target, VertexFormat format, size_t count) const override;
        Memory::TypedByteBuffer<uint32_t> mapIndices(RenderTarget *target, size_t count) const override;
        void setGroupSize(size_t groupSize) const override;

        void render(RenderTarget *target, const Pipeline &pipeline, std::initializer_list<ResourceBlock> resources) const override;
        void renderRange(RenderTarget *target, size_t elementCount, const Pipeline &pipeline, std::initializer_list<ResourceBlock> resources, size_t vertexOffset, IndexType<size_t> indexOffset = {}) const override;
        void renderInstanced(RenderTarget *target, size_t count, const Pipeline &pipeline, std::initializer_list<ResourceBlock> resources) const override;

    private:
        std::vector<size_t> mConstantBufferSizes;
        std::vector<D3D12_GPU_VIRTUAL_ADDRESS> mConstantGPUAddresses;

        bool mDepthChecking;
        bool mDepthWriting;

        mutable D3D12_GPU_VIRTUAL_ADDRESS mTempGPUAddress = 0;

        mutable bool mHasIndices = false;
        mutable UINT mElementCount;
        mutable VertexFormat mFormat;
        mutable size_t mGroupSize;

#if ENABLE_TASK_TRACKING
        size_t mTrackingId;
#endif
    };

}
}