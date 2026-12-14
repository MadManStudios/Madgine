#include "../opengllib.h"

#include "openglpipelineinstance.h"

#include "Generic/bytebuffer.h"

#include "Meta/math/matrix4.h"

#include "Madgine/renderloaders/gpumeshdata.h"

#include "Meta/reflect/metatable_impl.h"

#include "../openglrendercontext.h"
#include "../openglrendertarget.h"
#include "openglshader.h"
#include "opengltexture.h"
#include "openglvertexarray.h"

namespace Engine {
namespace Render {

    size_t uniformAlignment()
    {
        static size_t alignment = []() {
            GLint alignment;
            glGetIntegerv(GL_UNIFORM_BUFFER_OFFSET_ALIGNMENT, &alignment);
            GL_CHECK();
            return alignment;
        }();
        return alignment;
    }

    static constexpr GLenum sModes[] {
        GL_POINTS,
        GL_LINES,
        GL_TRIANGLES
    };

    OpenGLPipelineInstance::OpenGLPipelineInstance(const InstanceConfiguration &config)
        : PipelineInstance(config)
        , mConstantBufferSizes(config.bufferSizes)
        , mDepthChecking(config.depthChecking)
        , mDepthWriting(config.depthWriting)
    {
    }

    bool OpenGLPipelineInstance::bind(VertexFormat format, uintptr_t offset) const
    {
        if (mDepthChecking)
            glEnable(GL_DEPTH_TEST);
        else
            glDisable(GL_DEPTH_TEST);

        glDepthMask(mDepthWriting);

#if !OPENGL_ES || OPENGL_ES >= 31
        OpenGLRenderContext::getSingleton().bindFormat(format, offset);
#else
        mBufferOffset = offset;
        mFormat = format;
#endif

        return true;
    }

    Memory::WritableByteBuffer OpenGLPipelineInstance::mapParameters(size_t index)
    {
        size_t size = mConstantBufferSizes[index];

        Memory::Block block = OpenGLRenderContext::getSingleton().mTempAllocator.allocate(size, uniformAlignment());
        auto [buffer, offset] = OpenGLRenderContext::getSingleton().mTempMemoryHeap.resolve(block.mAddress);
#if !OPENGL_ES
        glBindBufferRange(GL_UNIFORM_BUFFER, index, buffer, offset, alignTo(block.mSize, 16));
        GL_CHECK();

        return { block.mAddress, block.mSize };
#else
        glBindBufferRange(GL_UNIFORM_BUFFER, index, buffer, offset, alignTo(block.mSize, 16));
        GL_CHECK();

        GLint location = glGetUniformBlockIndex(mHandle, ("buffer" + std::to_string(index)).c_str());
        GL_CHECK();

        if (location != -1) {
            glUniformBlockBinding(mHandle, location, index);
            GL_CHECK();
        }

        struct Deleter {
            void operator()(std::byte *data) const
            {
                glBindBuffer(GL_COPY_WRITE_BUFFER, mBuffer);
                GL_CHECK();

                glBufferSubData(GL_COPY_WRITE_BUFFER, mOffset, mSize, data);
                GL_CHECK();

                delete[] data;
            }

            GLuint mBuffer;
            uintptr_t mOffset;
            size_t mSize;
        };

        return { std::unique_ptr<std::byte[], Deleter> { new std::byte[size], { buffer, offset, size } }, size };

#endif
    }

    void OpenGLPipelineInstance::render(RenderTarget *target, const Pipeline &pipeline, std::initializer_list<ResourceBlock> resources) const
    {
#if OPENGL_ES
#    if OPENGL_ES < 31
        OpenGLRenderContext::getSingleton().bindFormat(mFormat, mBufferOffset);
#    elif OPENGL_ES < 32
        glBindVertexBuffer(0, mBuffer, mBufferOffset, mStride);
        GL_CHECK();
#    endif

        int location = glGetUniformLocation(mHandle, "SRGB_FRAMEBUFFER");
        GL_CHECK();
        if (location != -1) {
            glUniform1i(location, static_cast<OpenGLRenderTarget *>(target)->mIsSRGBTarget);
            GL_CHECK();
        }
#endif

        static_cast<const OpenGLPipeline &>(pipeline).bind();
        bindResources(std::move(resources));

        if (mHasIndices) {
            glDrawElements(mMode, mElementCount, GL_UNSIGNED_INT, reinterpret_cast<const void *>(mIndexOffset));
        } else
            glDrawArrays(mMode, 0, mElementCount);
        GL_CHECK();

        static_cast<OpenGLRenderTarget *>(target)->context()->unbindFormat();

        glBindBuffer(GL_ARRAY_BUFFER, 0);

        mHasIndices = false;
    }

    void OpenGLPipelineInstance::renderRange(RenderTarget *target, size_t elementCount, const Pipeline &pipeline, std::initializer_list<ResourceBlock> resources, size_t vertexOffset, IndexType<size_t> indexOffset) const
    {
        assert(elementCount <= mElementCount);

#if OPENGL_ES
#    if OPENGL_ES < 31
        OpenGLRenderContext::getSingleton().bindFormat(mFormat, mBufferOffset + vertexOffset * mStride);
        vertexOffset = 0;
#    elif OPENGL_ES < 32
        glBindVertexBuffer(0, mBuffer, mBufferOffset + vertexOffset * mStride, mStride);
        vertexOffset = 0;
        GL_CHECK();
#    endif

        int location = glGetUniformLocation(mHandle, "SRGB_FRAMEBUFFER");
        GL_CHECK();
        if (location != -1) {
            glUniform1i(location, static_cast<OpenGLRenderTarget *>(target)->mIsSRGBTarget);
            GL_CHECK();
        }
#endif

        static_cast<const OpenGLPipeline &>(pipeline).bind();
        bindResources(std::move(resources));

        if (mHasIndices) {
            assert(indexOffset);
#if !OPENGL_ES || OPENGL_ES >= 32
            glDrawElementsBaseVertex(mMode, elementCount, GL_UNSIGNED_INT, reinterpret_cast<const void *>(mIndexOffset + indexOffset * sizeof(uint32_t)), vertexOffset);
#else
            assert(vertexOffset == 0);
            glDrawElements(mMode, elementCount, GL_UNSIGNED_INT, reinterpret_cast<const void *>(mIndexOffset + indexOffset * sizeof(uint32_t)));
#endif
        } else
            glDrawArrays(mMode, vertexOffset, elementCount);
        GL_CHECK();
    }

    void OpenGLPipelineInstance::renderInstanced(RenderTarget *target, size_t count, const Pipeline &pipeline, std::initializer_list<ResourceBlock> resources) const
    {
#if OPENGL_ES
#    if OPENGL_ES < 31
        OpenGLRenderContext::getSingleton().bindFormat(mFormat, mBufferOffset);
#    elif OPENGL_ES < 32
        glBindVertexBuffer(0, mBuffer, mBufferOffset, mStride);
        GL_CHECK();
#    endif

        int location = glGetUniformLocation(mHandle, "SRGB_FRAMEBUFFER");
        GL_CHECK();
        if (location != -1) {
            glUniform1i(location, static_cast<OpenGLRenderTarget *>(target)->mIsSRGBTarget);
            GL_CHECK();
        }
#endif

        static_cast<const OpenGLPipeline &>(pipeline).bind();
        bindResources(std::move(resources));

        if (mHasIndices) {
            glDrawElementsInstanced(mMode, mElementCount, GL_UNSIGNED_INT, reinterpret_cast<const void *>(mIndexOffset), count);
        } else
            glDrawArraysInstanced(mMode, 0, mElementCount, count);
        GL_CHECK();

        static_cast<OpenGLRenderTarget *>(target)->context()->unbindFormat();

        glBindBuffer(GL_ARRAY_BUFFER, 0);

        mHasIndices = false;
    }

    Memory::WritableByteBuffer OpenGLPipelineInstance::mapTempBuffer(size_t elementSize, size_t count) const
    {
        size_t size = elementSize * count;

        Memory::Block block = OpenGLRenderContext::getSingleton().mTempAllocator.allocate(size, uniformAlignment());
        auto [buffer, offset] = OpenGLRenderContext::getSingleton().mTempMemoryHeap.resolve(block.mAddress);

#if !OPENGL_ES
        glBindBufferRange(GL_SHADER_STORAGE_BUFFER, 4, buffer, offset, block.mSize);
        GL_CHECK();

        return { block.mAddress, block.mSize };
#else

        size_t index = 4 * space;

        glBindBufferRange(GL_UNIFORM_BUFFER, index, buffer, offset, 10 * elementSize);
        GL_CHECK();

        GLint location = glGetUniformBlockIndex(mHandle, ("buffer" + std::to_string(index)).c_str());
        GL_CHECK();

        glUniformBlockBinding(mHandle, location, index);
        GL_CHECK();

        struct Deleter {
            void operator()(std::byte *data) const
            {
                glBindBuffer(GL_COPY_WRITE_BUFFER, mBuffer);
                GL_CHECK();

                glBufferSubData(GL_COPY_WRITE_BUFFER, mOffset, mSize, data);
                GL_CHECK();

                delete[] data;
            }

            GLuint mBuffer;
            uintptr_t mOffset;
            size_t mSize;
        };

        return { std::unique_ptr<std::byte[], Deleter> { new std::byte[size], { buffer, offset, size } }, size };

#endif
    }

    void OpenGLPipelineInstance::bindMesh(RenderTarget *target, const GPUMeshData &mesh) const
    {
        if (!bind(mesh.mFormat))
            return;

        auto [buffer, offset] = OpenGLRenderContext::getSingleton().mBufferMemoryHeap.resolve(mesh.mVertices.get());

#if !OPENGL_ES || OPENGL_ES >= 31
#    if !OPENGL_ES
        if (glBindVertexBuffer)
#    endif
            glBindVertexBuffer(0, buffer, offset, mesh.mFormat.stride());

#else
        glBindBuffer(GL_ARRAY_BUFFER, buffer);

        mBuffer = buffer;
        mBufferOffset = offset;
        mStride = mesh.mFormat.stride();
#endif

        mMode = sModes[mesh.mGroupSize - 1];

        if (mesh.mIndices) {
            auto [buffer, offset] = OpenGLRenderContext::getSingleton().mBufferMemoryHeap.resolve(mesh.mIndices.get());

            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, buffer);
            GL_CHECK();

            mIndexOffset = offset;

            mHasIndices = true;
        } else {
            mIndexOffset = 0;
            mHasIndices = false;
        }

        mElementCount = mesh.mElementCount;
    }

    Memory::WritableByteBuffer OpenGLPipelineInstance::mapVertices(RenderTarget *target, VertexFormat format, size_t count) const
    {
        size_t size = format.stride() * count;

        Memory::Block block = OpenGLRenderContext::getSingleton().mTempAllocator.allocate(size);
        auto [buffer, offset] = OpenGLRenderContext::getSingleton().mTempMemoryHeap.resolve(block.mAddress);

        if (!bind(format, offset))
            return {};

        glBindBuffer(GL_ARRAY_BUFFER, buffer);

#if !OPENGL_ES || OPENGL_ES >= 32
        glBindVertexBuffer(0, buffer, offset, format.stride());
        GL_CHECK();
#else
        mBuffer = buffer;
        mBufferOffset = offset;
        mStride = format.stride();
#endif

        mElementCount = count;

#if !OPENGL_ES
        return { block.mAddress, block.mSize };
#else
        struct Deleter {
            void operator()(std::byte *data) const
            {
                glBindBuffer(GL_COPY_WRITE_BUFFER, mBuffer);
                GL_CHECK();

                glBufferSubData(GL_COPY_WRITE_BUFFER, mOffset, mSize, data);
                GL_CHECK();

                delete[] data;
            }

            GLuint mBuffer;
            size_t mOffset;
            size_t mSize;
        };

        return { std::unique_ptr<std::byte[], Deleter> { new std::byte[size], { buffer, offset, size } }, size };
#endif
    }

    Memory::TypedByteBuffer<uint32_t> OpenGLPipelineInstance::mapIndices(RenderTarget *target, size_t count) const
    {
        size_t size = sizeof(uint32_t) * count;

#if !EMSCRIPTEN
        Memory::Block block = OpenGLRenderContext::getSingleton().mTempAllocator.allocate(size);
        auto [buffer, offset] = OpenGLRenderContext::getSingleton().mTempMemoryHeap.resolve(block.mAddress);
#else
        Memory::Block block = OpenGLRenderContext::getSingleton().mTempIndexAllocator.allocate(size);
        auto [buffer, offset] = OpenGLRenderContext::getSingleton().mTempIndexMemoryHeap.resolve(block.mAddress);
#endif

        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, buffer);
        GL_CHECK();

        mIndexOffset = offset;

        mElementCount = count;
        mHasIndices = true;

#if !OPENGL_ES
        return { static_cast<uint32_t *>(block.mAddress), block.mSize };
#else
        struct Deleter {
            void operator()(uint32_t *data) const
            {
                glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, mBuffer);
                GL_CHECK();

                glBufferSubData(GL_ELEMENT_ARRAY_BUFFER, mOffset, mSize, data);
                GL_CHECK();

                delete[] data;
            }

            GLuint mBuffer;
            size_t mOffset;
            size_t mSize;
        };

        return { std::unique_ptr<uint32_t[], Deleter> { new uint32_t[count], { buffer, offset, size } }, size };
#endif
    }

    void OpenGLPipelineInstance::setGroupSize(size_t groupSize) const
    {
        mMode = sModes[groupSize - 1];
    }

    void OpenGLPipelineInstance::bindResources(std::initializer_list<ResourceBlock> resources) const
    {
        size_t space = 2;
        for (ResourceBlock block : resources) {

            OpenGLResourceBlock<> *textures = block;
            for (size_t i = 0; i < textures->mSize; ++i) {
                size_t index = 4 * space + i;
                std::visit(overloaded {
                               [=](const ConstTexturePtr &tex) {
                                   glActiveTexture(GL_TEXTURE0 + index);
                                   if (tex)
                                       glBindTexture(std::static_pointer_cast<const OpenGLTexture>(tex)->target(), std::static_pointer_cast<const OpenGLTexture>(tex)->handle());
                                   else
                                       glBindTexture(GL_TEXTURE_2D, 0);

                                   GL_CHECK();

#if OPENGL_ES && OPENGL_ES < 31
                                   GLint location = glGetUniformLocation(mHandle, ("texture" + std::to_string(index)).c_str());
                                   GL_CHECK();
                                   glUseProgram(mHandle);
                                   glUniform1i(location, index);
                                   GL_CHECK();
#endif
                               },
                               [=](const GPUPtr<void> &ptr) {
                                   auto [buffer, offset] = OpenGLRenderContext::getSingleton().mBufferMemoryHeap.resolve(ptr.get());

                                   glBindBufferRange(GL_UNIFORM_BUFFER, index, buffer, offset, alignTo(ptr.size(), 16));
                                   GL_CHECK();

#if OPENGL_ES && OPENGL_ES < 31
                                   GLint location = glGetUniformBlockIndex(mHandle, ("buffer" + std::to_string(index)).c_str());
                                   GL_CHECK();
                                   glUniformBlockBinding(mHandle, location, index);
                                   GL_CHECK();
#endif
                               },
                               [=](const GPUPtr<Void[]> &ptr) {
                                   auto [buffer, offset] = OpenGLRenderContext::getSingleton().mBufferMemoryHeap.resolve(ptr.get());

#if OPENGL_ES && OPENGL_ES < 31
                                   glBindBufferRange(GL_UNIFORM_BUFFER, index, buffer, offset, alignTo(ptr.size(), 16));
                                   GL_CHECK();

                                   GLint location = glGetUniformBlockIndex(mHandle, ("buffer" + std::to_string(index)).c_str());
                                   GL_CHECK();
                                   glUniformBlockBinding(mHandle, location, index);
                                   GL_CHECK();
#else
                                   glBindBufferRange(GL_SHADER_STORAGE_BUFFER, index, buffer, offset, alignTo(ptr.size(), 16));
                                   GL_CHECK();
#endif
                               } },
                    textures->mResources[i]);
            }

            ++space;
        }

        
    }

}
}