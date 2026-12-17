#pragma once

#include "scopeptr.h"

namespace Engine {
namespace Reflect {

    template <typename Base = void>
    struct VirtualScopeBase : Base {
        virtual ScopePtr convertValue() = 0;
    };

    template <>
    struct VirtualScopeBase<void> {
        virtual ScopePtr convertValue() = 0;
    };

    template <typename T, typename Base = VirtualScopeBase<>>
    struct VirtualScope : Base {
        using Base::Base;
        virtual ScopePtr convertValue() override
        {
            return { this, table<meta_decayed_t<T>> };
        }
    };

    template struct META_EXPORT VirtualScopeBase<void>;

}
}