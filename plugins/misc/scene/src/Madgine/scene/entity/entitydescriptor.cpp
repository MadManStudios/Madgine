
#include "../../scenelib.h"

#include "entitydescriptor.h"

#include "Meta/reflect/ptr.h"
#include "Meta/serialize/helper/typedobjectserialize.h"

#include "Modules/uniquecomponent/uniquecomponentcollector.h"
#include "Modules/uniquecomponent/uniquecomponentregistry.h"

#include "Meta/reflect/metatable_impl.h"
#include "Meta/serialize/serializetable_impl.h"
#include "Meta/type/storageops_impl.h"

#include "entity.h"
#include "entitycomponentbase.h"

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
                [](const Reflect::Accessor *self, const Reflect::Value &desc) {
                    uint32_t index = Scene::Entity::EntityComponentRegistry::sComponentsByName().at(self->mName);
                    bool found = false;
                    Reflect::Result result = invoke_member([&](Scene::Entity::EntityDescriptor &desc) { found = desc.hasComponent(index); }, {}, desc);
                    return !result && found;
                },
                [](const Reflect::Accessor *self, Reflect::Value &ret, const Reflect::Value &desc, Reflect::ContextPtr context) -> Reflect::Result {
                    uint32_t index = Scene::Entity::EntityComponentRegistry::sComponentsByName().at(self->mName);
                    return invoke_member(ret, Reflect::dynamic_value_cast({ { Reflect::TypeEnum::ScopeValue }, Scene::Entity::EntityComponentRegistry::get(index).Reflect::TypeAnnotation::mType }, [=](Scene::Entity::EntityDescriptor &desc) { return desc.getComponent(index); }), context, desc);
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

METATABLE_BEGIN(Engine::Scene::Entity::EntityDescriptor)
    STORAGE_BEGIN(Engine::Scene::Entity::EntityDescriptor, Engine::Scene::Entity::EntityDescriptor)
    CONSTRUCTOR(Engine::Type::Variadic<std::variant<Reflect::Pointer<Engine::Scene::Entity::EntityComponentBase>, std::reference_wrapper<Engine::Behavior::BehaviorSender>>>)
    STORAGE_END(Engine::Scene::Entity::EntityDescriptor)
METATABLE_DYNAMIC_END(componentBuilder, componentInit, Engine::Scene::Entity::EntityDescriptor)

SERIALIZETABLE_BEGIN(Engine::Scene::Entity::EntityDescriptor)
    FIELD(mComponents, Serialize::ParentCreator<&Engine::Scene::Entity::EntityDescriptor::readComponent, &Engine::Scene::Entity::EntityDescriptor::writeComponent, &Engine::Scene::Entity::EntityDescriptor::clearComponents>)
    FIELD(mBehaviors)
SERIALIZETABLE_END(Engine::Scene::Entity::EntityDescriptor)

namespace Engine {
namespace Scene {
    namespace Entity {

        void ComponentDeleter::operator()(EntityComponentBase *component) const
        {
            EntityComponentRegistry::get(mType).destroy(component);
        }

        ComponentEntry::ComponentEntry(const Reflect::Pointer<EntityComponentBase> &component)
        {
            for (size_t i = 0; i < EntityComponentRegistry::sComponents().size(); ++i) {
                const EntityComponentRegistry::Annotations &annotation = EntityComponentRegistry::get(i);
                if (*annotation.Reflect::TypeAnnotation::mType == component.mType) {
                    mComponent = { construct(annotation, *static_cast<const EntityComponentBase *>(component.mScope)).release(), { i } };
                    return;
                }
            }
            throw 0;
        }

        ComponentEntry::ComponentEntry(uint32_t type)
            : mComponent { construct(EntityComponentRegistry::get(type)).release(), { type } }
        {
        }

        ComponentEntry::ComponentEntry(const ComponentEntry &other)
            : mComponent { construct(EntityComponentRegistry::get(other.mComponent.get_deleter().mType), *other.mComponent).release(), other.mComponent.get_deleter() }
        {
        }

        ComponentEntry &ComponentEntry::operator=(const ComponentEntry &other)
        {
            mComponent = { construct(EntityComponentRegistry::get(other.mComponent.get_deleter().mType), *other.mComponent).release(), other.mComponent.get_deleter() };
            return *this;
        }

        Serialize::StreamResult ComponentEntry::read(Serialize::FormattedSerializeStream &in)
        {
            return Serialize::SerializableDataPtr { mComponent.get(), EntityComponentRegistry::get(mComponent.get_deleter().mType).Serialize::TypeAnnotation::mType }.readState(in);
        }

        void ComponentEntry::write(Serialize::FormattedSerializeStream &out) const
        {
            Serialize::SerializableDataConstPtr { mComponent.get(), EntityComponentRegistry::get(mComponent.get_deleter().mType).Serialize::TypeAnnotation::mType }.writeState(out);
        }

        EntityDescriptor::EntityDescriptor(std::span<const std::variant<Reflect::Pointer<EntityComponentBase>, std::reference_wrapper<Behavior::BehaviorSender>>> inputs)
        {
            for (const auto &v : inputs) {
                std::visit(overloaded { [&](const Reflect::Pointer<EntityComponentBase> &component) {
                                           mComponents.emplace_back(component);
                                       },
                               [&](const std::reference_wrapper<const Behavior::BehaviorSender> &behavior) {
                                   mBehaviors.addBehavior(behavior);
                               } },
                    v);
            }
        }

        void EntityDescriptor::apply(Entity &entity) const
        {
            for (const ComponentEntry &entry : mComponents) {
                entity.copyComponent(entry.mComponent.get_deleter().mType, *entry.mComponent);
            }
            for (const Behavior::BehaviorSender &sender : mBehaviors.mEntries) {
                entity.behaviors().addBehavior(sender);
            }
        }

        bool EntityDescriptor::hasComponent(size_t index) const
        {
            return std::ranges::contains(mComponents, index, [](const auto &ptr) { return ptr.mComponent.get_deleter().mType; });
        }

        EntityComponentBase *EntityDescriptor::getComponent(size_t index) const
        {
            auto it = std::ranges::find(mComponents, index, [](const auto &ptr) { return ptr.mComponent.get_deleter().mType; });
            return it == mComponents.end() ? nullptr : it->mComponent.get();
        }

        Serialize::StreamResult EntityDescriptor::readComponent(Serialize::FormattedSerializeStream &in, uint32_t &type)
        {
            std::string tag;
            Serialize::beginExtendedTypedRead(in, tag);
            auto it = EntityComponentRegistry::sComponentsByName().find(tag);
            if (it == EntityComponentRegistry::sComponentsByName().end())
                throw 0;
            type = it->second;
            return {};
        }

        const char *EntityDescriptor::writeComponent(Serialize::FormattedSerializeStream &out, const ComponentEntry &p) const
        {
            return Serialize::beginExtendedTypedWrite(out, EntityComponentRegistry::sInstance().componentName(p.mComponent.get_deleter().mType));
        }

        void EntityDescriptor::clearComponents()
        {
            mComponents.clear();
        }

        void EntityDescriptor::addBehavior(Behavior::BehaviorSender behavior)
        {
            mBehaviors.addBehavior(std::move(behavior));
        }
    }
}
}
