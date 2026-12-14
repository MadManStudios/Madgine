#pragma once

#include "Meta/reflect/virtualscope.h"

#include "resourceloader.h"

namespace Engine {
namespace Resources {

    template <typename T, typename _Data, typename _Container = std::list<Placeholder<0>>, typename _Storage = Threading::GlobalStorage, typename _Base = ResourceLoaderInterface<T, _Data, _Container, _Storage>>
    struct VirtualResourceLoaderBase : ResourceLoaderVirtualBase<T, _Base> {

        using Base = _Base;

        using ResourceLoaderVirtualBase<T, Base>::ResourceLoaderVirtualBase;

        static Base::Resource *get(std::string_view name, T *loader = &Base::getSingleton())
        {
            return loader->getVImpl(name);
        }

        template <typename C = Base::Ctor>
        static Base::Resource *getOrCreateManual(std::string_view name, const Platform::Filesystem::Path &path = {}, C &&ctor = {}, T *loader = &Base::getSingleton())
        {
            return loader->getOrCreateManualVImpl(name, path, Base::toCtor(std::forward<C>(ctor)));
        }

        static typename Base::Handle load(std::string_view name, T *loader = &Base::getSingleton())
        {
            return loader->loadVImpl(name);
        }

        static typename Base::Handle load(typename Base::Resource *resource, T *loader = &Base::getSingleton())
        {
            return loader->loadVImpl(resource);
        }

        static void unload(std::unique_ptr<_Data> ptr, T *loader = &Base::getSingleton())
        {
            return loader->unloadVImpl(std::move(ptr));
        }

        static void resetHandle(const typename Base::Handle &handle, T *loader = &Base::getSingleton())
        {
            return loader->resetHandleVImpl(handle);
        }

        static typename Base::Handle refreshHandle(const typename Base::Handle &handle, T *loader = &Base::getSingleton())
        {
            return loader->refreshHandleVImpl(handle);
        }

        template <typename C = typename Base::Ctor>
        static typename Base::Handle loadManual(std::string_view name, const Platform::Filesystem::Path &path = {}, C &&ctor = {}, T *loader = &Base::getSingleton())
        {
            return loader->loadManualVImpl(
                name, path, Base::toCtor(std::forward<C>(ctor)));
        }

        template <typename C>
        static typename Base::Handle loadUnnamed(C &&ctor, T *loader = &Base::getSingleton())
        {
            return loader->loadUnnamedVImpl(Base::toCtor(std::forward<C>(ctor)));
        }

        static typename Base::Data *getDataPtr(const typename Base::Handle &handle, T *loader = nullptr, bool verified = true)
        {
            if (!handle)
                return nullptr;
            if constexpr (Containers::container_traits<typename Base::DataContainer>::has_dependent_handle) {
                if (!loader)
                    loader = &Base::getSingleton();
                return loader->getDataPtrVImpl(handle, verified);
            } else {
                return handle.mData->verified(verified);
            }
        }

        static typename Base::ResourceDataInfo *getInfo(const typename Base::Handle &handle, T *loader = nullptr)
        {
            if (!handle)
                return nullptr;
            if constexpr (Containers::container_traits<typename Base::DataContainer>::has_dependent_handle) {
                if (!loader)
                    loader = &Base::getSingleton();
                return loader->getInfoVImpl(handle);
            } else {
                return &handle.mData->mInfo;
            }
        }

        static ResourceControl *getControl(const typename Base::Handle &handle, T *loader = nullptr)
        {
            if (!handle)
                return nullptr;
            if constexpr (Containers::container_traits<typename Base::DataContainer>::has_dependent_handle) {
                if (!loader)
                    loader = &Base::getSingleton();
                return loader->getControlVImpl(handle);
            } else {
                return &handle.mData->mControl;
            }
        }

        virtual std::vector<const Reflect::MetaTable *> resourceTypes() const override
        {
            std::vector<const Reflect::MetaTable *> result = ResourceLoaderBase::resourceTypes();
            result.push_back(table<typename Base::Resource>);
            return result;
        }

        virtual typename Base::Handle loadManualVImpl(std::string_view name, const Platform::Filesystem::Path &path = {}, typename Base::Ctor ctor = {}) = 0;
        virtual typename Base::Handle loadUnnamedVImpl(typename Base::Ctor ctor) = 0;
        virtual typename Base::Resource *getVImpl(std::string_view name) = 0;
        virtual typename Base::Resource *getOrCreateManualVImpl(std::string_view name, const Platform::Filesystem::Path &path = {}, typename Base::Ctor ctor = {}) = 0;
        virtual typename Base::Handle loadVImpl(std::string_view name) = 0;
        virtual typename Base::Handle loadVImpl(typename Base::Resource *resource) = 0;
        virtual void unloadVImpl(std::unique_ptr<_Data> ptr) = 0;
        virtual void resetHandleVImpl(const typename Base::Handle &handle) = 0;
        virtual typename Base::Handle refreshHandleVImpl(const typename Base::Handle &handle) = 0;
        virtual typename Base::Data *getDataPtrVImpl(const typename Base::Handle &handle, bool verified) = 0;
        virtual typename Base::ResourceDataInfo *getInfoVImpl(const typename Base::Handle &handle) = 0;
        virtual ResourceControl *getControlVImpl(const typename Base::Handle &handle) = 0;
    };

    template <typename T, typename _Data, typename _Base>
    struct VirtualResourceLoaderImpl : Plugins::VirtualComponentImpl<T, Reflect::VirtualScope<T, ResourceLoaderImpl<T, _Data, _Base>>, _Base> {

        using Data = _Data;
        using Base = _Base;

        using Self = Plugins::VirtualComponentImpl<T, Reflect::VirtualScope<T, ResourceLoaderImpl<T, Data, Base>>, _Base>;

        using Self::Self;

        typename Base::OriginalHandle loadManualVImpl(std::string_view name, const Platform::Filesystem::Path &path = {}, typename Base::Ctor ctor = {}) override
        {
            return Self::loadManual(name, path, std::move(ctor), static_cast<T *>(this));
        }
        typename Base::OriginalHandle loadUnnamedVImpl(typename Base::Ctor ctor) override
        {
            return Self::loadUnnamed(std::move(ctor));
        }
        typename Base::Resource *getVImpl(std::string_view name) override
        {
            return Self::get(name, static_cast<T *>(this));
        }
        typename Base::Resource *getOrCreateManualVImpl(std::string_view name, const Platform::Filesystem::Path &path = {}, typename Base::Ctor ctor = {}) override
        {
            if (ctor)
                return Self::getOrCreateManual(name, path, std::move(ctor), static_cast<T *>(this));
            else
                return Self::getOrCreateManual(name, path, {}, static_cast<T *>(this));
        }
        typename Base::OriginalHandle loadVImpl(std::string_view name) override
        {
            return Self::load(name, static_cast<T *>(this));
        }
        typename Base::OriginalHandle loadVImpl(typename Base::Resource *resource) override
        {
            return Self::load(static_cast<typename Self::Resource *>(resource), Platform::Filesystem::FileEventType::FILE_CREATED, static_cast<T *>(this));
        }
        void unloadVImpl(std::unique_ptr<typename Base::Data> data) override
        {
            return Self::unload(std::unique_ptr<Data> { static_cast<Data *>(data.release()) });
        }
        void resetHandleVImpl(const typename Base::OriginalHandle &handle) override
        {
            Self::resetHandle(handle, static_cast<T *>(this));
        }
        typename Base::OriginalHandle refreshHandleVImpl(const typename Base::OriginalHandle &handle) override
        {
            return Self::refreshHandle(handle, static_cast<T *>(this));
        }
        typename Base::Data *getDataPtrVImpl(const typename Base::OriginalHandle &handle, bool verified) override
        {
            return Self::getDataPtr(handle, static_cast<T *>(this), verified);
        }
        typename Base::ResourceDataInfo *getInfoVImpl(const typename Base::OriginalHandle &handle) override
        {
            return Self::getInfo(handle, static_cast<T *>(this));
        }
        ResourceControl *getControlVImpl(const typename Base::OriginalHandle &handle) override
        {
            return Self::getControl(handle, static_cast<T *>(this));
        }
    };

}
}

#define VIRTUALRESOURCELOADERBASE(Loader)                                                   \
    VIRTUALUNIQUECOMPONENTBASE(Loader)                                                      \
                                                                                            \
    METATABLE_BEGIN_EX(1, Loader)                                                           \
    METATABLE_END_EX(2, Loader)                                                             \
                                                                                            \
    METATABLE_BEGIN_BASE_EX(3, Loader::Resource, Engine::Resources::ResourceBase)           \
        STORAGE_BEGIN_EX(4, Loader::Resource, Loader::Resource *)                           \
        FACTORY_EX(5, [](std::string_view name) { return Loader::get(name); }, std::string) \
        STORAGE_END_EX(6, Loader::Resource)                                                 \
    METATABLE_END_EX(7, Loader::Resource)

#define VIRTUALRESOURCELOADERIMPL(Loader, Base)                  \
    UNIQUECOMPONENT(Loader)                                      \
                                                                 \
    METATABLE_BEGIN_BASE_EX(1, Loader, Base)                     \
        MEMBER_EX(2, mResources)                                 \
    METATABLE_END_EX(3, Loader)                                  \
                                                                 \
    METATABLE_BEGIN_BASE_EX(4, Loader::Resource, Base::Resource) \
    METATABLE_END_EX(5, Loader::Resource)