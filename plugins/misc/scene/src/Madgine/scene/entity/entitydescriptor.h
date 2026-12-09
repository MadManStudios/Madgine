#pragma once

#include "Meta/reflect/ptr.h"
#include "Meta/serialize/hierarchy/serializableunit.h"

#include "Modules/uniquecomponent/component_index.h"

#include "Madgine/behavior/behaviorlist.h"

#include "entitycomponentcollector.h"

namespace Engine {
namespace Scene {
    namespace Entity {

        struct MADGINE_SCENE_EXPORT ComponentDeleter {
            size_t mType;

            void operator()(EntityComponentBase *component) const;
        };

        struct ComponentEntry {
            template <Concepts::DecayedNoneOf<ComponentEntry> ComponentType>
                requires std::derived_from<ComponentType, EntityComponentBase>
            ComponentEntry(ComponentType &&component)
                : mComponent(new ComponentType(std::forward<ComponentType>(component)), { Plugins::component_index<ComponentType>() })
            {
            }

            ComponentEntry(const Reflect::Pointer<EntityComponentBase> &component);
            explicit ComponentEntry(uint32_t type);

            ComponentEntry(const ComponentEntry &other);
            ComponentEntry(ComponentEntry &&) = default;

            ComponentEntry &operator=(const ComponentEntry &other);
            ComponentEntry &operator=(ComponentEntry &&) = default;

            template <typename Context>
            friend Serialize::StreamResult tag_invoke(const Serialize::apply_map_t &, ComponentEntry &e, Serialize::FormattedSerializeStream &in, bool success, Context &&context)
            {
                return {};
            }

            template <typename... Configs, typename Context>
            friend void tag_invoke(Serialize::set_active_t<Configs...>, ComponentEntry &e, bool active, bool existenceChanged, Context &&)
            {
            }

            std::unique_ptr<EntityComponentBase, ComponentDeleter> mComponent;

        private:
            template <typename T, typename... Configs>
            friend struct Serialize::Operations;
            Serialize::StreamResult read(Serialize::FormattedSerializeStream &in);
            void write(Serialize::FormattedSerializeStream &out) const;
        };

        template <typename T>
        concept ComponentOrBehavior = std::derived_from<T, EntityComponentBase> || std::same_as<std::decay_t<T>, Behavior::BehaviorSender>;

        struct EntityDescriptor {
            SERIALIZABLEUNIT(EntityDescriptor)

            template <ComponentOrBehavior... ComponentOrBehavior>
            EntityDescriptor(ComponentOrBehavior &&...componentOrBehavior)
            {
                ([&, this]() {
                    if constexpr (std::derived_from<ComponentOrBehavior, EntityComponentBase>) {
                        mComponents.emplace_back(std::forward<ComponentOrBehavior>(componentOrBehavior));
                    } else if constexpr (std::same_as<std::decay_t<ComponentOrBehavior>, Behavior::BehaviorSender>) {
                        mBehaviors.addBehavior(std::forward<ComponentOrBehavior>(componentOrBehavior));
                    } else {
                        static_assert(false);
                    }
                }(),
                    ...);
            }

            EntityDescriptor(std::span<const std::variant<Reflect::Pointer<EntityComponentBase>, std::reference_wrapper<Behavior::BehaviorSender>>> inputs);

            bool hasComponent(size_t index) const;
            EntityComponentBase *getComponent(size_t index) const;
            template <std::derived_from<EntityComponentBase> Component>
            void addComponent(Component &&component)
            {
                mComponents.emplace_back(std::forward<Component>(component));
            }

            void addBehavior(Behavior::BehaviorSender behavior);

            void apply(Entity &entity) const;

        private:
            Serialize::StreamResult readComponent(Serialize::FormattedSerializeStream &in, uint32_t &type);
            const char *writeComponent(Serialize::FormattedSerializeStream &out, const ComponentEntry &p) const;
            void clearComponents();

            std::vector<ComponentEntry> mComponents;
            Behavior::BehaviorList mBehaviors;
        };

    }
}

namespace Serialize {

    template <typename... Configs>
    struct Operations<Scene::Entity::ComponentEntry, Configs...> {

        template <typename Context>
        static StreamResult read(Serialize::FormattedSerializeStream &in, Scene::Entity::ComponentEntry &entry, const char *name, Context &&context)
        {
            return entry.read(in);
        }

        template <typename Context>
        static void write(Serialize::FormattedSerializeStream &out, const Scene::Entity::ComponentEntry &entry, const char *name, Context &&context)
        {
            entry.write(out);
        }

        static StreamResult visitStream(FormattedSerializeStream &in, const char *name, const StreamVisitor &visitor)
        {
            throw 0;
        }
    };

}

}