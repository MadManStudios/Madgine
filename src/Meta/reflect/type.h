#pragma once

#include "Generic/closure.h"
#include "Generic/containers/bits/array.h"
#include "Generic/execution/concepts.h"
#include "Generic/keyvalue.h"

#include "../meta_decay.h"
#include "table_forward.h"

namespace Engine {
namespace Reflect {

    using TypeList = type_pack<
#define VALUE_SEP ,
#define VALUE_TYPE(Name, Storage, ...) type_pack<__VA_ARGS__>::transform<std::decay_t>
#include "valuedefinclude.h"
        >;

    using ValueStorageList = type_pack<
#define VALUE_SEP ,
#define VALUE_TYPE(Name, Storage, ...) std::decay_t<Storage>
#include "valuedefinclude.h"
        >;

    template <typename T>
    concept PrimitiveType = TypeList::contains<T>;

    template <typename T>
    concept ValueStorage = ValueStorageList::contains<T>;

    enum class TypeEnum : unsigned char {
#define VALUE_SEP ,
#define VALUE_TYPE(Name, Storage, ...) Name##Value
#include "valuedefinclude.h"
        ,
        MAX
    };

    struct META_EXPORT TypeIndex {
        TypeEnum mIndex;

        constexpr TypeIndex(TypeEnum index = TypeEnum::NullValue)
            : mIndex(index)
        {
        }

        constexpr operator TypeEnum() const
        {
            return mIndex;
        }

        std::string_view toString() const;
        std::string_view toTypeName() const;
    };

    enum class ExtendedTypeEnum : unsigned char {
        GenericType = static_cast<unsigned char>(TypeEnum::MAX),
        VariantType,
        EXTENDED_MAX
    };

    struct META_EXPORT ExtendedTypeIndex {
        static constexpr size_t bitCount = std::bit_width(static_cast<unsigned char>(ExtendedTypeEnum::EXTENDED_MAX) - 1u);

        Containers::BitArray<(sizeof(uintptr_t) * 8) / bitCount, bitCount, ExtendedTypeEnum> mTypeList;

        constexpr ExtendedTypeIndex(TypeIndex t)
        {
            mTypeList[0] = static_cast<ExtendedTypeEnum>(t.mIndex);
        }

        constexpr ExtendedTypeIndex(ExtendedTypeEnum t)
        {
            mTypeList[0] = t;
        }

        constexpr ExtendedTypeIndex(ExtendedTypeIndex t, auto &&inner)
        {
            mTypeList[0] = t;

            size_t offset = 1;
            for (ExtendedTypeIndex index : inner) {
                size_t i = 0;
                int mark = 1;
                do {
                    --mark;
                    ExtendedTypeEnum type = index.mTypeList[i];
                    mTypeList[i + offset] = type;
                    if (type == static_cast<ExtendedTypeEnum>(TypeEnum::AssociativeRangeValue) || type == ExtendedTypeEnum::VariantType) {
                        mark += 2;
                    }
                    if (type == static_cast<ExtendedTypeEnum>(TypeEnum::SequenceRangeValue) || type == static_cast<ExtendedTypeEnum>(TypeEnum::BindingValue)) {
                        mark += 1;
                    }
                    ++i;
                } while (mark > 0);
                offset += i;
            }
        }

        constexpr bool canAccept(TypeIndex valueType)
        {
            return mTypeList[0] == ExtendedTypeEnum::GenericType || static_cast<TypeEnum>(static_cast<ExtendedTypeEnum>(mTypeList[0])) == valueType;
        }

        constexpr bool isRegular(size_t level = 0) const
        {
            return static_cast<TypeEnum>(static_cast<ExtendedTypeEnum>(mTypeList[level])) < TypeEnum::MAX;
        }

        constexpr std::pair<ExtendedTypeIndex, ExtendedTypeIndex> unwrapVariant()
        {
            assert(mTypeList[0] == ExtendedTypeEnum::VariantType);

            std::pair<ExtendedTypeIndex, ExtendedTypeIndex> result { {}, {} };
            int i = 1;

            for (int j = 0; j < 2; ++j) {
                ExtendedTypeIndex &current = (&result.first)[j];

                int mark = 1;
                int out = 0;
                do {
                    --mark;
                    current.mTypeList[out] = mTypeList[i];
                    if (current.mTypeList[out] == static_cast<ExtendedTypeEnum>(TypeEnum::AssociativeRangeValue) || current.mTypeList[out] == ExtendedTypeEnum::VariantType) {
                        assert(mark == 0);
                        mark = 2;
                    }
                    if (current.mTypeList[out] == static_cast<ExtendedTypeEnum>(TypeEnum::SequenceRangeValue) || current.mTypeList[out] == static_cast<ExtendedTypeEnum>(TypeEnum::BindingValue)) {
                        assert(mark == 0);
                        mark = 1;
                    }
                    ++i;
                    ++out;
                } while (mark > 0);
            }

            return result;
        }

        constexpr operator ExtendedTypeEnum() const
        {
            return mTypeList[0];
        }

        constexpr operator TypeIndex() const
        {
            assert(isRegular());
            return static_cast<TypeEnum>(static_cast<ExtendedTypeEnum>(mTypeList[0]));
        }

        constexpr std::strong_ordering operator<=>(const ExtendedTypeIndex &other) const = default;
        constexpr bool operator==(const ExtendedTypeIndex &other) const = default;

        constexpr bool operator==(const TypeIndex &other) const
        {
            return static_cast<TypeEnum>(static_cast<ExtendedTypeEnum>(mTypeList[0])) == other;
        }

        constexpr bool operator!=(const TypeIndex &other) const
        {
            return static_cast<TypeEnum>(static_cast<ExtendedTypeEnum>(mTypeList[0])) != other;
        }

        constexpr bool operator==(const ExtendedTypeEnum &other) const
        {
            return mTypeList[0] == other;
        }

        constexpr bool operator!=(const ExtendedTypeEnum &other) const
        {
            return mTypeList[0] != other;
        }

        std::string_view toString(size_t level = 0) const;

    private:
        constexpr ExtendedTypeIndex() = default;
    };

    union SecondaryTypeInfo {

        constexpr SecondaryTypeInfo()
            : mDummy(nullptr)
        {
        }

        constexpr SecondaryTypeInfo(std::nullptr_t)
            : mDummy(nullptr)
        {
        }

        constexpr SecondaryTypeInfo(const MetaTable **metaTable)
            : mMetaTable(metaTable)
        {
        }

        constexpr SecondaryTypeInfo(const FunctionTable **functionTable)
            : mFunctionTable(functionTable)
        {
        }

        constexpr SecondaryTypeInfo(const EnumMetaTable *enumTable)
            : mEnumTable(enumTable)
        {
        }

        std::strong_ordering compare(TypeIndex index, const SecondaryTypeInfo &other) const
        {
            switch (index) {
            case TypeEnum::ScopeValue:
                return *mMetaTable <=> *other.mMetaTable;
            case TypeEnum::ApiFunctionValue:
            case TypeEnum::BoundApiFunctionValue:
                return *mFunctionTable <=> *other.mFunctionTable;
            case TypeEnum::EnumValue:
                return mEnumTable <=> other.mEnumTable;
            default:
                return mDummy <=> other.mDummy;
            }
        }

        const void *mDummy;
        const MetaTable **mMetaTable;
        const FunctionTable **mFunctionTable;
        const EnumMetaTable *mEnumTable;
    };

    struct META_EXPORT Type {
        TypeIndex mType;
        SecondaryTypeInfo mSecondary;

        bool canAccept(const Type &valueType);
        std::string toString() const;
        std::string toTypeName() const;

        std::strong_ordering operator<=>(const Type &other) const
        {
            if (auto cmp = mType <=> other.mType; cmp != 0)
                return cmp;
            return mSecondary.compare(mType, other.mSecondary);
        }
        bool operator==(const Type &other) const
        {
            return mType == other.mType && mSecondary.compare(mType, other.mSecondary) == 0;
        }
    };

    struct META_EXPORT ExtendedType {
        ExtendedTypeIndex mType;
        SecondaryTypeInfo mSecondary;

        constexpr ExtendedType(ExtendedTypeIndex type, SecondaryTypeInfo secondary = {})
            : mType(type)
            , mSecondary(secondary)
        {
        }

        constexpr ExtendedType(ExtendedTypeIndex type, std::initializer_list<ExtendedType> innerDesc)
            : mType(type, innerDesc | std::views::transform(&ExtendedType::mType))
            , mSecondary(innerDesc.begin()->mSecondary)
        {
            // assert(!innerKeyDesc.mSecondary.mDummy || !innerValueDesc.mSecondary.mDummy || innerKeyDesc.mSecondary.mDummy == innerValueDesc.mSecondary.mDummy);
        }

        constexpr ExtendedType(const Type &desc)
            : mType(desc.mType)
            , mSecondary(desc.mSecondary)
        {
        }

        constexpr bool canAccept(const Type &valueType) const
        {
            if (mType == ExtendedTypeEnum::GenericType)
                return true;
            return static_cast<Type>(*this).canAccept(valueType);
        }

        constexpr bool isCompatible(const ExtendedType &valueType)
        {
            if (mType.isRegular())
                return valueType.canAccept(*this);
            if (valueType.mType.isRegular())
                return canAccept(valueType);
            return mType == valueType.mType;
        }

        constexpr std::pair<ExtendedType, ExtendedType> unwrapVariant()
        {
            std::pair<ExtendedTypeIndex, ExtendedTypeIndex> indices = mType.unwrapVariant();
            return { { indices.first, mSecondary }, { indices.second, mSecondary } };
        }

        constexpr operator Type() const
        {
            if (!mType.isRegular())
                throw 0;
            return { mType, mSecondary };
        }

        constexpr std::strong_ordering operator<=>(const ExtendedType &other) const
        {
            if (auto cmp = mType <=> other.mType; cmp != 0)
                return cmp;
            return mSecondary.compare(mType, other.mSecondary);
        }
        constexpr bool operator==(const ExtendedType &other) const
        {
            return mType == other.mType && mSecondary.compare(mType, other.mSecondary) == 0;
        }

        std::string toString(size_t level = 0) const;
    };

    template <typename T>
    constexpr TypeIndex toTypeIndex()
    {
        if constexpr (PrimitiveType<T>) {
            return static_cast<TypeEnum>(TypeList::index<size_t, T>);
        } else if constexpr (Concepts::InstanceOf<T, Engine::Flags>) {
            return TypeEnum::FlagsValue;
        } else if constexpr (std::ranges::range<T>) {
            if constexpr (std::same_as<KeyType_t<std::ranges::range_value_t<T>>, Void>)
                return TypeEnum::SequenceRangeValue;
            else
                return TypeEnum::AssociativeRangeValue;
        } else if constexpr (Execution::AnySender<T>) {
            return TypeEnum::SenderValue;
        } else if constexpr (Concepts::Pointer<T>) {
            if constexpr (std::is_function_v<std::remove_pointer_t<T>>)
                return TypeEnum::FunctionValue;
            else if constexpr (std::same_as<std::remove_cv_t<std::remove_pointer_t<T>>, FunctionTable>)
                return TypeEnum::ApiFunctionValue;
            else
                return TypeEnum::ScopeValue;
        } else if (std::is_lvalue_reference_v<T>) {
            return TypeEnum::ScopeValue;
        } else {
            return TypeEnum::OwnedValueValue;
        }
    }

    template <typename T>
    decltype(auto) convert_Value(T &&t)
    {
        if constexpr (Concepts::InstanceOf<std::decay_t<T>, std::reference_wrapper>)
            return convert_Value(t.get());
        else if constexpr (Concepts::InstanceOf<std::decay_t<T>, std::unique_ptr>) {
            if constexpr (std::is_lvalue_reference_v<T>)
                return convert_Value(*t);
            else
                return convert_Value(std::move(*t));
        } else if constexpr (requires(T t) { t.convertValue(); })
            return std::forward<T>(t).convertValue();
        else
            return std::forward<T>(t);
    }

    template <typename T>
    using convert_Value_t = std::invoke_result_t<decltype(convert_Value<T>), T>;

    template <typename Ty>
    constexpr ExtendedType toType()
    {
        static_assert(!requires { typename std::decay_t<Ty>::no_value_type; });

        using T = convert_Value_t<Ty>;

        static_assert(!Concepts::InstanceOf<std::decay_t<T>, std::reference_wrapper>);

        if constexpr (Concepts::InstanceOf<std::decay_t<T>, Pointer>) {
            return toType<typename std::decay_t<T>::type *>();
        } else if constexpr (Concepts::InstanceOf<std::decay_t<T>, std::variant>) {
            return { { ExtendedTypeEnum::VariantType }, { toType<typename Concepts::is_instance<std::decay_t<T>, std::variant>::argument_types::template select<0>>(), toType<typename Concepts::is_instance<std::decay_t<T>, std::variant>::argument_types::template select<1>>() } };
        } else if constexpr (Concepts::InstanceOf<std::decay_t<T>, std::optional>) {
            return { { ExtendedTypeEnum::VariantType }, { toType<typename Concepts::is_instance<std::decay_t<T>, std::optional>::argument_types::template unpack_unique<>>(), toType<std::monostate>() } };
        } else if constexpr (std::same_as<std::decay_t<T>, ScopePtr>) {
            return { { TypeEnum::ScopeValue }, static_cast<const MetaTable **>(nullptr) };
        } else if constexpr (PrimitiveType<std::decay_t<T>>) {
            return { toTypeIndex<std::decay_t<T>>() };
        } else if constexpr (std::same_as<std::remove_reference_t<T>, Value>) {
            return { ExtendedTypeEnum::GenericType };
        } else if constexpr (Concepts::InstanceOf<std::decay_t<T>, Engine::Flags>) {
            return { { TypeEnum::FlagsValue }, &std::decay_t<T>::Representation::sTable };
        } else if constexpr (Concepts::InstanceOf<std::decay_t<T>, EnumImpl>) {
            return { { TypeEnum::EnumValue }, &std::decay_t<T>::Representation::sTable };
        } else if constexpr (Execution::AnyBinding<std::decay_t<T>>) {
            constexpr ExtendedType inner = toType<std::decay_t<typename std::decay_t<T>::type>>();
            if constexpr (inner.mType == TypeEnum::ScopeValue || inner.mType == TypeEnum::OwnedValueValue) {
                return { { TypeEnum::ScopeBindingValue }, &table<std::remove_pointer_t<std::decay_t<typename std::decay_t<T>::type>>> };
            } else {
                return { { TypeEnum::BindingValue }, { inner } };
            }
        } else if constexpr (Execution::AnySender<T>) {
            return { { TypeEnum::SenderValue }, nullptr };
        } else if constexpr (std::ranges::range<T>) {
            if constexpr (std::same_as<KeyType_t<std::ranges::range_value_t<T>>, Void>)
                return { { TypeEnum::SequenceRangeValue }, { toType<std::ranges::range_reference_t<T>>() } };
            else
                return { { TypeEnum::AssociativeRangeValue }, { toType<KeyType_t<std::ranges::range_reference_t<T>>>(), toType<ValueType_t<std::ranges::range_reference_t<T>>>() } };
        } else if constexpr (Concepts::InstanceOfA<std::decay_t<T>, TypedBoundApiFunction>) {
            return { { TypeEnum::BoundApiFunctionValue }, Concepts::is_instance_auto<std::decay_t<T>, TypedBoundApiFunction>::arguments::value };
        } else if constexpr (Concepts::InstanceOf<std::decay_t<T>, Engine::__generic_impl__::ClosureImpl>) {
            return { { TypeEnum::FunctionValue }, nullptr };
        } else if constexpr (Concepts::Pointer<std::decay_t<T>>) {
            if constexpr (Concepts::Function<std::remove_pointer_t<T>>)
                // return { { ValueTypeEnum::ApiFunctionValue }, nullptr };
                throw 0;
            else if constexpr (std::same_as<std::remove_cv_t<std::remove_pointer_t<T>>, FunctionTable>)
                // return { { ValueTypeEnum::ApiFunctionValue }, nullptr };
                throw 0;
            else {
                return { { TypeEnum::ScopeValue }, &table<meta_decayed_t<std::remove_pointer_t<std::decay_t<T>>>> };
            }
        } else if (std::is_lvalue_reference_v<T>) {
            return { { TypeEnum::ScopeValue }, &table<meta_decayed_t<std::remove_reference_t<T>>> };
        } else {
            return { { TypeEnum::OwnedValueValue }, &table<meta_decayed_t<std::remove_reference_t<T>>> };
        }
    }

    template <typename Ty>
    constexpr bool isCopying()
    {
        static_assert(!requires { typename std::decay_t<Ty>::no_value_type; });

        using T = convert_Value_t<Ty>;

        static_assert(!Concepts::InstanceOf<std::decay_t<T>, std::reference_wrapper>);

        if constexpr (std::ranges::range<Ty>)
            return !std::ranges::borrowed_range<Ty>;

        return !std::is_lvalue_reference_v<T> || PrimitiveType<std::decay_t<T>>;
    }

}
}