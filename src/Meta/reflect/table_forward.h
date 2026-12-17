#pragma once

#include "Generic/closure.h"

namespace Engine {
namespace Reflect {

    template <typename T>
    concept MetaTableType = Concepts::NoneOf<T, Void, ScopePtr, Value, Result, std::monostate, float> && !std::is_pointer_v<T> && !std::is_const_v<T>;

}
}

DLL_IMPORT_VARIABLE(const Engine::Reflect::MetaTable, table, Engine::Reflect::MetaTableType);
