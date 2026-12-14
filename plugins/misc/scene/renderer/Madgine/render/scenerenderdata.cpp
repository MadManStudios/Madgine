#include "../scenerendererlib.h"

#include "scenerenderdata.h"

#include "Generic/containers/safeiterator.h"

#include "Modules/threading/taskqueue.h"

#include "Madgine/render/rendercontext.h"
#include "Madgine/scene/behavior/animation.h"
#include "Madgine/scene/entity/components/material.h"
#include "Madgine/scene/entity/components/mesh.h"
#include "Madgine/scene/entity/components/skeleton.h"
#include "Madgine/scene/entity/components/transform.h"
#include "Madgine/scene/entity/entitycomponentlist.h"
#include "Madgine/scene/scenemanager.h"

#include "camerascenerenderdata.h"
#include "scene_hlsl.h"

namespace Engine {
namespace Render {

    SceneRenderData::SceneRenderData(Scene::SceneManager &scene)
        : mScene(scene)
    {
        mScene.taskQueue().queue([this]() -> Threading::Task<void> {
            std::chrono::steady_clock::duration acc = 0s;
            while (mScene.taskQueue().running()) {
                co_await mScene.simulationClock().wait_fixed(16667us, acc);
                if (mInterpolate) {
                    co_await mScene.mutex().locked(AccessMode::READ, [this]() {
                        auto &transforms = mScene.entityComponentList<Scene::Entity::Transform>().data();

                        auto now = mScene.now();

                        auto it1 = transforms.nodes_begin();
                        auto it2 = mData.begin();
                        for (size_t i = 0; i < mDataSize; ++i, ++it1, ++it2) {

                            if (it1->unsafeAccess().isFree())
                                continue;

                            Scene::Entity::Entity &e = *it1->unsafeAccess().mEntity;
                            Scene::Entity::Transform &t = it1->unsafeAccess().mComponent;
                            EntityRenderData &d = *it2;

                            it1->unsafeAccess().mTeleported = false;

                            d.mPreviousTransform = t;
                            d.mLastUpdate = now;
                        }
                    });
                }
            }
        });
    }

    SceneRenderData::~SceneRenderData() { }

    void SceneRenderData::interpolateTransform(EntityRenderData &d, const Scene::Entity::EntityComponentStorage<Scene::Entity::Transform> &t, Scene::Entity::Entity &e)
    {
        size_t frame = this->frame();

        if (d.mLastRenderedFrame < frame) {
            d.ensureAlive(mScene);

            if (mInterpolate && !t.mTeleported) {
                float alpha = Math::clamp(std::chrono::duration_cast<std::chrono::duration<float, std::micro>>(mScene.animationClock().lastTick() - d.mLastUpdate).count() / 16667.0f, 0.0f, 1.0f);

                Scene::Entity::Transform interpolated;

                interpolated.mPosition = Math::lerp(d.mPreviousTransform.mPosition, t.mComponent.mPosition, alpha);
                interpolated.mScale = t.mComponent.mScale;
                interpolated.mOrientation = Math::slerp(d.mPreviousTransform.mOrientation, t.mComponent.mOrientation, alpha);
                d.mTransformMatrix = interpolated.matrix();
            } else {
                d.mTransformMatrix = t.mComponent.matrix();
            }

            if (Scene::Entity::EntityPtr parent = e.parent()) {
                Execution::access_binding(parent, [&](Scene::Entity::Entity &parent) {
                    Scene::Entity::Transform *t = parent.getComponent<Scene::Entity::Transform>();
                    if (t) {
                        if (!d.mParentTransform || &d.mParentTransform->mComponent != t) {
                            d.mParentTransform = nullptr;
                            d.mParentData = nullptr;
                            auto &transforms = mScene.entityComponentList<Scene::Entity::Transform>().data();
                            auto it = std::find_if(transforms.nodes_begin(), transforms.nodes_end(), [&](auto &node) { return &node.unsafeAccess().mComponent == t; });
                            if (it != transforms.nodes_end()) {
                                d.mParentTransform = &*it;
                                d.mParentData = &*std::next(mData.begin(), std::distance(transforms.nodes_begin(), it));
                            }
                        }
                        if (d.mParentData) {
                            interpolateTransform(*d.mParentData, *d.mParentTransform, parent);
                            d.mTransformMatrix = d.mParentData->mTransformMatrix * d.mTransformMatrix;
                        }
                    }
                });
            }

            d.mLastRenderedFrame = frame;
        }
    }

    Threading::ImmediateTask<RenderFuture> SceneRenderData::render(RenderContext *context)
    {
        co_await mScene.updateFrame([context](Scene::Entity::Skeleton *skeleton) -> Memory::TypedByteBuffer<Math::Matrix4[]> {
            throw "TODO";
                /*if (!skeleton->mBoneMatrices) {
                    skeleton->mBoneMatrices = context->allocateBuffer<Math::Matrix4[]>(skeleton->data()->mBones.size());
                }
                return context->mapBuffer(skeleton->mBoneMatrices);*/ });

        co_await mScene.mutex().locked(AccessMode::READ, [this]() {
            auto &transforms = mScene.entityComponentList<Scene::Entity::Transform>().data();

            size_t size = transforms.nodes_size();

            if (mData.size() < size) {
                mData.resize(size);
                mDataSize = size;
            }

            auto it1 = transforms.nodes_begin();
            auto it2 = mData.begin();
            for (; it1 != transforms.nodes_end(); ++it1, ++it2) {

                EntityRenderData &d = *it2;

                if (it1->unsafeAccess().isFree()) {
                    d.markDead();
                    continue;
                }

                Scene::Entity::Entity &e = *it1->unsafeAccess().mEntity;
                Scene::Entity::EntityComponentStorage<Scene::Entity::Transform> &t = it1->unsafeAccess();

                Scene::Entity::Mesh *m = e.getComponent<Scene::Entity::Mesh>();
                d.mMesh = m && m->mMesh.available() && m->worldVisible(e) ? m->mMesh : GPUMeshLoader::Handle {};
                if (!d.mMesh) {
                    continue;
                }

                interpolateTransform(d, t, e);

                d.mCastShadows = m->mCastShadows;

                Scene::Entity::Material *mat = e.getComponent<Scene::Entity::Material>();

                if (mat) {
                    d.mDiffuseColor = Math::Vector4 { mat->mDiffuseColor };
                    d.mResource = mat->mResourceBlock ? mat->mResourceBlock->mResourceBlock.operator Engine::Render::ResourceBlock() : ResourceBlock {};
                    d.mMaterialShader = mat->mMaterialShader;
                } else {
                    d.mDiffuseColor = { 1.0f, 1.0f, 1.0f, 1.0f };
                    d.mResource = {};
                    d.mMaterialShader = {};
                }

                // TODO
                // Scene::Entity::Skeleton *skeleton = e.getComponent<Scene::Entity::
            }
        });
        co_return {};
    }

    void SceneRenderData::setup(RenderContext *context)
    {        
        HLSL::default_materialResourceBlock0 block;
        block.material.shininess = 128.0f;
        block.material.hasTexture = false;
        block.material.hasDistanceField = false;
        mDefaultMaterial = block.toResourceBlock(context).first;
    }

    void SceneRenderData::shutdown(RenderContext *context)
    {
        mData.clear();

        context->destroyResourceBlock(mDefaultMaterial);
    }

    ResourceBlock SceneRenderData::defaultMaterial()
    {
        return mDefaultMaterial;
    }

    void SceneRenderData::setInterpolating(bool interpolating)
    {
        mInterpolate = interpolating;
    }

    bool SceneRenderData::interpolating() const
    {
        return mInterpolate;
    }

    Threading::TaskQueue &SceneRenderData::queue(RenderContext *)
    {
        return mScene.taskQueue();
    }

    void EntityRenderData::ensureAlive(Scene::SceneManager &scene)
    {
        if (!alive())
            mLastUpdate = scene.animationClock().lastTick();
    }

    void EntityRenderData::markDead()
    {
        mLastUpdate = std::chrono::steady_clock::time_point::min();
        mMesh = {};
    }

    bool EntityRenderData::alive() const
    {
        return mLastUpdate.revert() != std::chrono::steady_clock::time_point::min();
    }

    CameraSceneRenderData &SceneRenderData::registerCamera(Camera &camera)
    {
        auto [it, b] = mCameras.try_emplace(&camera, *this, camera);
        ++it->second.mRefCount;
        return it->second;
    }

    void SceneRenderData::unregisterCamera(Camera &camera)
    {
        mCameras.erase(&camera);
    }

}
}