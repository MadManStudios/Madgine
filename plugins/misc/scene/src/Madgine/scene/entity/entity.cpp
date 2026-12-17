#include "../../scenelib.h"

#include "entity.h"

#include "Generic/execution/algorithm.h"

#include "Meta/serialize/helper/typedobjectserialize.h"

#include "Modules/uniquecomponent/uniquecomponentcollector.h"

#include "Meta/reflect/metatable_impl.h"
#include "Meta/serialize/serializetable_impl.h"

#include "../scenemanager.h"
#include "entitycomponentbase.h"
#include "entitycomponentcollector.h"
#include "entitycomponentlistbase.h"
#include "entitysender.h"

namespace Engine {

static constexpr auto componentBuilder()
{
    std::array<Reflect::Accessor, 32> accessors;

    return accessors;
}

static void componentInit(std::array<Reflect::Accessor, 32> &accessors)
{
#if ENABLE_PLUGINS
    Scene::Entity::EntityComponentCollector::addInitializer([&]() {
#endif
        size_t i = 0;
        for (const auto &[name, index] : Scene::Entity::EntityComponentRegistry::sComponentsByName()) {
            accessors[i] = { name.data(),
                [](const Reflect::Accessor *self, const Reflect::Value &entity) {
                    uint32_t index = Scene::Entity::EntityComponentRegistry::sComponentsByName().at(self->mName);
                    bool found = false;
                    Reflect::Result result = invoke_member([&](Scene::Entity::Entity &entity) { found = entity.hasComponent(index); }, {}, entity);
                    return !result && found;
                },
                [](const Reflect::Accessor *self, Reflect::Value &ret, const Reflect::Value &entity, Reflect::ContextPtr context) -> Reflect::Result {
                    uint32_t index = Scene::Entity::EntityComponentRegistry::sComponentsByName().at(self->mName);
                    return invoke_member(ret, Reflect::dynamic_value_cast({ { Reflect::TypeEnum::ScopeValue }, Scene::Entity::EntityComponentRegistry::get(index).Reflect::TypeAnnotation::mType }, [=](Scene::Entity::Entity &entity) { return entity.getComponent(index); }), context, entity);
                },
                nullptr,
                Reflect::ExtendedType {
                    Reflect::ExtendedTypeIndex { Reflect::TypeEnum::ScopeValue }, Scene::Entity::EntityComponentRegistry::get(index).Reflect::TypeAnnotation::mType } };
            i++;
        }
#if ENABLE_PLUGINS
    });
#endif
}

}

METATABLE_BEGIN(Engine::Scene::Entity::Entity)
    STORAGE_BEGIN(Engine::Scene::Entity::Entity, Engine::Scene::Entity::EntityPtr)
    STORAGE_END(Engine::Scene::Entity::Entity)
    NAMED_MEMBER(Name, mName)
    READONLY_PROPERTY(Behaviors, behaviors)
    READONLY_PROPERTY(Lifetime, lifetimeBase)
    FUNCTION(endLifetime)
METATABLE_DYNAMIC_END(componentBuilder, componentInit, Engine::Scene::Entity::Entity)

SERIALIZETABLE_BEGIN(Engine::Scene::Entity::Entity)
    FIELD(mParent)
    FIELD(mComponents, Serialize::ParentCreator<&Engine::Scene::Entity::Entity::readComponent, &Engine::Scene::Entity::Entity::writeComponent, &Engine::Scene::Entity::Entity::clearComponents>)
    FIELD(mBehaviors)
SERIALIZETABLE_END(Engine::Scene::Entity::Entity)

namespace Engine {

namespace Scene {
    namespace Entity {
        /*Entity::Entity(const Entity &other, bool local)
            : SerializableUnit(other)
            , mName(other.mName)
            , mLocal(local)
            , mSceneManager(other.mSceneManager)
        {
        }*/

        /* Entity::Entity(Entity &&other, bool local)
            : SyncableUnitEx(std::move(other))
            , mName(std::move(other.mName))
            , mLocal(local)
            , mComponents(std::move(other.mComponents))
            , mSceneManager(other.mSceneManager)
        {
        }*/

        Entity::Entity(SceneContainer &container, const std::string &name, EntityPtr parent, EntityHandle *handle)
            : mName(name)
            , mHandle(handle)
            , mContainer(container)
            , mLifetime(&container.lifetime())
            , mParent(std::move(parent))
        {
        }

        Entity::~Entity()
        {
            assert(mComponents.empty());
        }

        const std::string &Entity::key() const
        {
            return mName;
        }

        const std::string &Entity::name() const
        {
            return mName;
        }

        EntityComponentBase *Entity::getComponent(uint32_t i)
        {
            auto it = mComponents.physical().find(i);
            if (it == mComponents.physical().end())
                return nullptr;
            return &it->mComponent;
        }

        const EntityComponentBase *Entity::getComponent(uint32_t i) const
        {
            auto it = mComponents.physical().find(i);
            if (it == mComponents.physical().end())
                return nullptr;
            return &it->mComponent;
        }

        EntityComponentBase *Entity::getComponent(std::string_view name)
        {
            return getComponent(EntityComponentRegistry::sComponentsByName().at(name));
        }

        const EntityComponentBase *Entity::getComponent(std::string_view name) const
        {
            return getComponent(EntityComponentRegistry::sComponentsByName().at(name));
        }

        bool Entity::hasComponent(size_t i)
        {
            return mComponents.contains(i);
        }

        bool Entity::hasComponent(std::string_view name)
        {
            return hasComponent(EntityComponentRegistry::sComponentsByName().at(name));
        }

        EntityComponentBase *Entity::addComponent(std::string_view name)
        {
            return addComponent(EntityComponentRegistry::sComponentsByName().at(name));
        }

        EntityComponentBase *Entity::addComponent(size_t i)
        {
            auto it = mComponents.physical().find(i);
            if (it != mComponents.physical().end()) {
                return &it->mComponent;
            } else {
                auto it = mComponents.emplace(i, sceneMgr().entityComponentList(i).emplace(*this));
                return &it->mComponent;
            }
        }

        EntityComponentBase *Entity::copyComponent(size_t i, const EntityComponentBase &component)
        {
            auto it = mComponents.physical().find(i);
            if (it != mComponents.physical().end()) {
                EntityComponentRegistry::get(i).copy(it->mComponent, component);
                return &it->mComponent;
            } else {
                auto it = mComponents.emplace(i, sceneMgr().entityComponentList(i).emplace(*this, component));
                return &it->mComponent;
            }
        }

        void Entity::removeComponent(std::string_view name)
        {
            removeComponent(EntityComponentRegistry::sComponentsByName().at(name));
        }

        void Entity::removeComponent(size_t i)
        {
            auto it = mComponents.find(i);
            assert(it != mComponents.physical().end());
            EntityComponentBase &comp = it->mComponent;
            mComponents.erase(it);
            sceneMgr().entityComponentList(i).erase(comp);
        }

        void Entity::clearComponents()
        {
            while (!mComponents.empty())
                removeComponent(mComponents.begin()->mType);
        }

        void Entity::startLifetime()
        {
            throw 0;
        }

        void Entity::endLifetime()
        {
            mLifetime.end();
        }

        EntityPtr Entity::pointer()
        {
            return mSelf;
        }

        EntityHandle *Entity::handle()
        {
            return mHandle;
        }

        Execution::Future<Serialize::MessageResult, EntityPtr> Entity::createNestedEntity(const std::string &name, EntityDescriptor init, Closure<void(EntityPtr)> cb, Closure<void(Serialize::MessageResult)> onError)
        {
            Execution::Promise<Serialize::MessageResult, EntityPtr> promise;
            Execution::Future<Serialize::MessageResult, EntityPtr> future = promise.getFuture();

            mLifetime.attach(mContainer.mutex().locked(AccessMode::WRITE, [this, name, init { std::move(init) }]() mutable {
                EntityPtr result;
                mLifetime.attach(
                    EntitySender { {}, mContainer, name, mSelf, std::move(init), result });
                assert(result);
                return result;
            }) | Execution::then([cb { std::move(cb) }](auto ptr) { if (cb) cb(ptr); return ptr; })
                | Execution::onError(onError ? std::move(onError) : [](Serialize::MessageResult) {}) | Execution::with_receiver(std::move(promise)));

            return future;
        }

        Debug::DebuggableLifetime<Reflect::get_reflect_contextual> &Entity::lifetime()
        {
            return mLifetime;
        }

        Debug::DebuggableLifetimeBase &Entity::lifetimeBase()
        {
            return mLifetime;
        }

        Serialize::StreamResult Entity::readComponent(Serialize::FormattedSerializeStream &in, uint32_t &type, OutRef<EntityComponentBase> &ptr)
        {
            std::string name;
            STREAM_PROPAGATE_ERROR(Serialize::beginExtendedTypedRead(in, name));
            type = EntityComponentRegistry::sComponentsByName().at(name);
            ptr = sceneMgr().entityComponentList(type).emplace(*this);
            return {};
        }

        const char *Entity::writeComponent(Serialize::FormattedSerializeStream &out, const EntityComponentHandle &p) const
        {
            return Serialize::beginExtendedTypedWrite(out, EntityComponentRegistry::sComponentName(p.mType));
        }

        void Entity::handleEntityEvent(const typename Containers::mutable_set<EntityComponentHandle, std::less<>>::iterator &it, int op)
        {
            switch (op) {
            case Containers::BEFORE | Containers::RESET:
                throw "TODO";
            case Containers::AFTER | Containers::RESET:
                throw "TODO";
            case Containers::AFTER | Containers::EMPLACE:
                sceneMgr().entityComponentList(it->mType).init(it->mComponent, *this);
                break;
            case Containers::BEFORE | Containers::ERASE:
                sceneMgr().entityComponentList(it->mType).finalize(it->mComponent, *this);
                break;
            }
        }

        Threading::DataMutex &Entity::mutex() const
        {
            return sceneMgr().mutex();
        }

        SceneManager &Entity::sceneMgr() const
        {
            return mContainer.sceneMgr();
        }

        /* EntityComponentPtr<EntityComponentBase> Entity::Helper::operator()(const EntityComponentOwningHandle<EntityComponentBase> &p) const
        {
            return { p, &mEntity->sceneMgr() };
        }*/

        Behavior::BehaviorList &Entity::behaviors()
        {
            return mBehaviors;
        }

        SceneContainer &Entity::container()
        {
            return mContainer;
        }

        const SceneContainer &Entity::container() const
        {
            return mContainer;
        }

        void Entity::onActivate(Serialize::CallbackTiming timing, bool active, bool existenceChanged)
        {
            assert(existenceChanged);
            if (timing == Serialize::CallbackTiming::AFTER && active) {
                mBehaviors.instantiate(mLifetime);
            }
        }

        void Entity::dtor()
        {
            if (isSynced()) {
                Serialize::set_synced(*this, false);
            }

            if (mHandle)
                container().remove(pointer());

            clearComponents();
        }

        void Entity::setParent(EntityPtr parent)
        {
            if (parent == mSelf)
                return;
            EntityPtr ptr = parent;
            while (Execution::access_binding(ptr, [&](Entity &e) {
                        EntityPtr next = e.mParent;
                        ptr = next;
                        if (next == mSelf) {
                            e.setParent({});
                            return false;
                        } else {
                            return true;
                        } }))
                ;
            // TODO: check for cycles in parent hierarchy
            mParent = parent;
        }

        const EntityPtr &Entity::parent() const
        {
            return mParent;
        }

    }
}
}
