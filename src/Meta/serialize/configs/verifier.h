#pragma once

#include "Generic/context.h"

#include "../context.h"
#include "../hierarchy/syncfunction.h"
#include "../streams/streamresult.h"
#include "configselector.h"

namespace Engine {
namespace Serialize {

    struct VerifierCategory;

    struct DefaultVerifier {
        using Category = VerifierCategory;

        template <typename Context, typename... Args>
        static StreamResult verify(Context &&, Args &&...)
        {
            return {};
        }
    };
    template <auto f, typename R, typename T, typename... Args>
    struct CustomVerifierImpl {
        using Category = VerifierCategory;

        template <typename Context, typename... ExplicitArgs>
        static StreamResult verify(Context &&context, ExplicitArgs... args)
        {
            bool verified = false;
            return context_invoke([&](auto &&...contextual) -> StreamResult {
                return TupleUnpacker::unpackTuple([&](auto &&...args) {
                    return f(std::forward<decltype(args)>(args)..., std::forward<decltype(contextual)>(contextual)...);
                },
                    std::forward_as_tuple(std::forward<ExplicitArgs>(args)...), make_index_pack<context_args<decltype(f)>::size> {});                
            },
                context_contextual<decltype(f)> {}, context);
        }
    };

    template <auto f, typename R, typename T, typename... Args>
    struct ParentVerifierImpl {
        using Category = VerifierCategory;

        template <typename Context, typename... ExplicitArgs>
        static StreamResult verify(Context &&context, ExplicitArgs... args)
        {
            return context_invoke([&](T &parent, auto &&...contextual) -> StreamResult {
                return TupleUnpacker::unpackTuple([&](auto &&...args) {
                    return (parent.*f)(std::forward<decltype(args)>(args)..., std::forward<decltype(contextual)>(contextual)...);
                },
                    std::forward_as_tuple(std::forward<ExplicitArgs>(args)...), make_index_pack<context_args<decltype(f)>::size> {});                
                return {};
            },
                typename context_contextual<decltype(f)>::template prepend<Contextual<T>> {}, context);
        }
    };

    template <auto f>
    using ParentVerifier = FunctionCapture<ParentVerifierImpl, f>;
    template <auto f>
    using CustomVerifier = FunctionCapture<CustomVerifierImpl, f>;

    template <typename... Configs>
    using VerifierSelector = ConfigSelectorDefault<VerifierCategory, DefaultVerifier, Configs...>;

}
}