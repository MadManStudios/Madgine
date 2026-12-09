#include "../scenelib.h"

#include "scenemanager.h"

#include "Generic/execution/execution.h"

#include "Meta/serialize/configs/controlled.h"
#include "Meta/serialize/configs/guard.h"

#include "Modules/threading/awaitables/awaitabletimepoint.h"
#include "Modules/uniquecomponent/uniquecomponentcollector.h"

#include "Madgine/app/application.h"

#include "Meta/reflect/metatable_impl.h"
#include "Meta/serialize/serializetable_impl.h"

#include "behavior/animation.h"
#include "entity/components/skeleton.h"
#include "entity/entity.h"
#include "entity/entitycomponentlistbase.h"
#include "scenecomponentbase.h"

UNIQUECOMPONENT3(Engine::Scene::SceneManager, Engine::Serialize::NoParent<Engine::Scene::SceneManager>);

METATABLE_BEGIN(Engine::Scene::SceneManager)
    // TODO
    // SYNCABLEUNIT_MEMBERS()
    MEMBER(mSceneComponents)
    MEMBER(mContainers)
    MEMBER(mAmbientLightColor)
    MEMBER(mSunLightColor)
    MEMBER(mSunLightDirection)
    MEMBER(mSunLightOrthographic)
METATABLE_END(Engine::Scene::SceneManager)

SERIALIZETABLE_BEGIN(Engine::Scene::SceneManager)
    FIELD(mSceneComponents, Serialize::ControlledConfig<KeyCompare<std::unique_ptr<Engine::Scene::SceneComponentBase>>>)
SERIALIZETABLE_END(Engine::Scene::SceneManager)

METATABLE_BEGIN(Engine::Scene::SceneManager::ContainerData)
    PROXY(mContainer)
METATABLE_END(Engine::Scene::SceneManager::ContainerData)

namespace Engine {
namespace Scene {

    SceneManager::ContainerData::ContainerData(SceneManager &manager)
        : mContainer(manager)
    {
    }

    SceneManager::SceneManager(Core::Application &app)
        : VirtualScope(app)
        , mMutex("SceneData", app.taskQueue())
        , mLifetime(&app.lifetime())
        , mSimulationClock(app.clock().now())
        , mAnimationClock(app.clock().now())
        , mFrameClock(std::chrono::steady_clock::now())
        , mSceneComponents(*this)
        , mEntityComponentLists(Entity::EntityComponentListTag {})
    {
    }

    SceneManager::SceneManager(Core::Application &app, std::nullopt_t)
        : VirtualScope(app)
        , mMutex("SceneData", app.taskQueue())
        , mLifetime(std::nullopt)
        , mSimulationClock(app.clock().now())
        , mAnimationClock(app.clock().now())
        , mFrameClock(std::chrono::steady_clock::now())
        , mSceneComponents(*this)
        , mEntityComponentLists(Entity::EntityComponentListTag {})
    {
    }

    SceneManager::~SceneManager()
    {
    }

    std::string_view SceneManager::key() const
    {
        return "SceneManager";
    }

    Threading::Task<bool> SceneManager::init()
    {
        for (const std::unique_ptr<SceneComponentBase> &component : mSceneComponents) {
            if (!co_await component->callInit())
                co_return false;
        }

        taskQueue().queue([this]() -> Threading::Task<void> {
            std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();
            while (taskQueue().running()) {
                mSimulationClock.tick(mApp.clock().now());
                now += std::chrono::microseconds { 1000000 / 60 };
                co_await now;
            }
        });

        co_return true;
    }

    Threading::Task<void> SceneManager::finalize()
    {
        // assert(mEntities.empty());
        // assert(mLocalEntities.empty());

        for (const std::unique_ptr<SceneComponentBase> &component : mSceneComponents) {
            co_await component->callFinalize();
        }
    }

    SceneComponentBase &SceneManager::getComponent(size_t i)
    {
        return mSceneComponents.get(i);
    }

    size_t SceneManager::getComponentCount()
    {
        return mSceneComponents.size();
    }

    Threading::DataMutex &SceneManager::mutex()
    {
        return mMutex;
    }

    Threading::Task<void> SceneManager::updateFrame(Closure<Memory::TypedByteBuffer<Math::Matrix4[]>(Entity::Skeleton *)> callback)
    {
        std::chrono::microseconds frameTimeSinceLastFrame = mFrameClock.tick(std::chrono::steady_clock::now());
        std::chrono::microseconds sceneTimeSinceLastFrame = mAnimationClock.tick(now());

        std::vector<Entity::AnimationState *> doneAnimations;

        co_await mMutex.locked(Engine::AccessMode::READ, [this, &callback, &doneAnimations, frameTimeSinceLastFrame, sceneTimeSinceLastFrame]() {
            for (const std::unique_ptr<SceneComponentBase> &comp : mSceneComponents) {
                comp->updateFrame(frameTimeSinceLastFrame, sceneTimeSinceLastFrame);
            }

            std::unique_lock lock { mAnimationMutex };
            for (auto it = mAnimationStates.begin(); it != mAnimationStates.end();) {

                Entity::AnimationState *animation = *it;

                Entity::Skeleton *skeleton = animation->entity()->getComponent<Scene::Entity::Skeleton>();

                const Render::SkeletonDescriptor *data = skeleton->data();
                if (data) {
                    // size_t boneCount = data->mBones.size();
                    auto buffer = callback(skeleton);

                    if (animation->updateRender(frameTimeSinceLastFrame, sceneTimeSinceLastFrame, buffer.mData)) {
                        doneAnimations.push_back(animation);
                        it = mAnimationStates.erase(it);
                    } else {
                        ++it;
                    }

                    /* if (Scene::Entity::Transform *transform = animation->entity()->getComponent<Scene::Entity::Transform>()) {
                    for (size_t i = 0; i < boneCount; ++i) {
                        Vector4 v1 = buffer[i].Transpose() * data->mBones[i].mOffsetMatrix.Inverse() * Vector4 { 0.0f, 0.0f, 0.0f, 1.0f };
                        Vector4 v2 = v1 + Vector4 { 0.0f, 1.0f, 0.0f, 0.0f };
                        if (data->mBones[i].mFirstChild) {
                            size_t j = data->mBones[i].mFirstChild;
                            v2 = buffer[j].Transpose() * data->mBones[j].mOffsetMatrix.Inverse() * Vector4 { 0.0f, 0.0f, 0.0f, 1.0f };
                        }

                        Im3D::Arrow3D(IM3D_LINES, 0.2f, v1.xyz(), v2.xyz(), { .mTransform = transform->matrix() });
                    }
                }*/
                } else {
                    ++it;
                }
            }
        });

        for (Entity::AnimationState *state : doneAnimations) {
            state->set_value();
        }
    }

    void SceneManager::clear()
    {
        if (endLifetime())
            startLifetime();
    }

    Execution::IntervalClock<Threading::CustomTimepoint> &SceneManager::simulationClock()
    {
        return mSimulationClock;
    }

    Execution::IntervalClock<Threading::CustomTimepoint> &SceneManager::animationClock()
    {
        return mAnimationClock;
    }

    Threading::CustomTimepoint Engine::Scene::SceneManager::simulationEpoch() const
    {
        return mSimulationEpoch;
    }

    SceneContainer &SceneManager::container(std::string_view name)
    {
        return mContainers.try_emplace(std::string { name }, *this).first->second.mContainer;
    }

    void SceneManager::addAnimation(Entity::AnimationState *animation)
    {
        std::unique_lock lock { mAnimationMutex };
        mAnimationStates.push_back(animation);
    }

    bool SceneManager::stopAnimation(Entity::AnimationState *animation)
    {
        std::unique_lock lock { mAnimationMutex };
        return std::erase(mAnimationStates, animation) == 1;
    }

    void SceneManager::startLifetime()
    {
        mSimulationEpoch = now();
        if (mLifetime.parent()) {
            mApp.lifetime().attach(mLifetime | Behavior::context_set(this));
        } else {
            Execution::detach(mLifetime | Behavior::context_set(this));
        }
        for (ContainerData &container : kvValues(mContainers)) {
            container.mContainer.startLifetime();
        }
    }

    bool SceneManager::endLifetime()
    {
        return mLifetime.end();
    }

    Debug::DebuggableLifetime<Reflect::get_reflect_contextual> &SceneManager::lifetime()
    {
        return mLifetime;
    }

    std::string_view SceneManager::containerName(const SceneContainer *container) const
    {
        auto it = std::ranges::find_if(mContainers, [=](const std::pair<const std::string, ContainerData> &p) { return container == &p.second.mContainer; });
        return it->first;
    }

}
}
