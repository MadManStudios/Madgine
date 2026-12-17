#pragma once

#include "../callable_view.h"
#include "../defaultassign.h"
#include "../heapobject.h"
#include "../proxy.h"
#include "emplace.h"

namespace Engine {
namespace Containers {

    struct VirtualSentinel {
    };

    namespace __generic_impl__ {

        template <typename... RefT>
        struct VirtualRangeBase;

        template <typename... RefT>
        struct VirtualIteratorBase {
            virtual ~VirtualIteratorBase() = default;
            virtual void increment() = 0;
            virtual void getValue(CallableView<void(RefT...)> cb) const = 0;
            virtual void setValue(const RefT &...val) const = 0;
            virtual std::unique_ptr<VirtualIteratorBase<RefT...>> clone() const = 0;
            virtual bool compare(VirtualIteratorBase<RefT...> &other) const = 0;
            virtual bool ended() const = 0;

            const std::shared_ptr<VirtualRangeBase<RefT...>> &range() const
            {
                return mRange;
            }

        protected:
            VirtualIteratorBase(std::shared_ptr<VirtualRangeBase<RefT...>> range)
                : mRange(std::move(range))
            {
            }

            std::shared_ptr<VirtualRangeBase<RefT...>> mRange;
        };

        template <typename It, typename EndIt, typename Reader, typename Writer, typename... RefT>
        struct VirtualIteratorImpl : VirtualIteratorBase<RefT...> {

            template <typename It2, typename EndIt2>
            VirtualIteratorImpl(It2 &&it, EndIt2 &&end, std::shared_ptr<VirtualRangeBase<RefT...>> range)
                : VirtualIteratorBase<RefT...>(std::move(range))
                , mIt(std::forward<It2>(it))
                , mEnd(std::forward<EndIt2>(end))
            {
            }

            void increment() override
            {
                ++mIt;
            }

            void getValue(CallableView<void(RefT...)> cb) const override
            {
                Reader {}(cb, *mIt);
            }

            void setValue(const RefT &...val) const override
            {
                if constexpr (requires { Writer {}(*mIt, val...); })
                    Writer {}(*mIt, val...);
                else
                    throw 0;
            }

            std::unique_ptr<VirtualIteratorBase<RefT...>> clone() const override
            {
                return std::make_unique<VirtualIteratorImpl<It, EndIt, Reader, Writer, RefT...>>(mIt, mEnd, this->mRange);
            }

            bool compare(VirtualIteratorBase<RefT...> &other) const override
            {
                if (auto *otherImpl = dynamic_cast<VirtualIteratorImpl<It, EndIt, Reader, Writer, RefT...> *>(&other)) {
                    return mIt == otherImpl->mIt;
                } else {
                    return false;
                }
            }

            bool ended() const override
            {
                return mIt == mEnd;
            }

            It get() const
            {
                return mIt;
            }

        private:
            It mIt;
            EndIt mEnd;
        };

    }

    template <typename... RefT>
    struct VirtualIterator {

        using iterator_category = std::input_iterator_tag;
        using value_type = std::conditional_t<sizeof...(RefT) == 1, std::decay_t<first_t<RefT...>>, std::tuple<std::decay_t<RefT>...>>;
        using difference_type = ptrdiff_t;
        using pointer = void;
        using reference = value_type;

        VirtualIterator() = default;

        VirtualIterator(std::unique_ptr<__generic_impl__::VirtualIteratorBase<RefT...>> impl)
            : mImpl(std::move(impl))
        {
        }

        VirtualIterator(const VirtualIterator<RefT...> &other)
            : mImpl(other.mImpl->clone())
        {
        }

        VirtualIterator(VirtualIterator<RefT...> &&other)
            : mImpl(std::move(other.mImpl))
        {
        }

        VirtualIterator<RefT...> &operator=(const VirtualIterator<RefT...> &other)
        {
            mImpl = other.mImpl->clone();
            return *this;
        }

        VirtualIterator<RefT...> &operator=(VirtualIterator<RefT...> &&other)
        {
            mImpl = std::move(other.mImpl);
            return *this;
        }

        VirtualIterator<RefT...> &operator++()
        {
            mImpl->increment();
            return *this;
        }

        VirtualIterator<RefT...> operator++(int)
        {
            VirtualIterator<RefT...> temp = *this;
            ++*this;
            return temp;
        }

        void get(CallableView<void(RefT...)> cb) const
        {
            mImpl->getValue(cb);
        }

        void set(const RefT &...val) const
        {
            mImpl->setValue(val...);
        }

        value_type operator*() const
        {
            value_type result;
            get([&result](RefT... v) { result = { v... }; });
            return result;
        }

        bool operator==(const VirtualIterator &other) const
        {
            return mImpl->compare(*other.mImpl);
        }

        bool operator==(const VirtualSentinel &other) const
        {
            return ended();
        }

        friend bool operator==(const VirtualSentinel &other, const VirtualIterator &it)
        {
            return it.ended();
        }

        bool operator!=(const VirtualSentinel &other) const
        {
            return !ended();
        }

        friend bool operator!=(const VirtualSentinel &other, const VirtualIterator &it)
        {
            return !it.ended();
        }

        bool ended() const
        {
            return mImpl->ended();
        }

        __generic_impl__::VirtualIteratorBase<RefT...> *get() const
        {
            return mImpl.get();
        }

    private:
        std::unique_ptr<__generic_impl__::VirtualIteratorBase<RefT...>> mImpl;
    };

    namespace __generic_impl__ {

        template <typename... RefT>
        struct VirtualRangeBase {
            virtual ~VirtualRangeBase() = default;
            virtual VirtualIterator<RefT...> begin(std::shared_ptr<VirtualRangeBase<RefT...>> self) = 0;
            virtual VirtualIterator<RefT...> insert(const VirtualIterator<RefT...> &where, std::shared_ptr<VirtualRangeBase<RefT...>> self) = 0;
            virtual VirtualIterator<RefT...> insert(const VirtualSentinel &where, std::shared_ptr<VirtualRangeBase<RefT...>> self) = 0;
            virtual bool isCopying() const = 0;
            virtual bool isReference() const = 0;
            virtual bool canInsert() const = 0;
        };

        template <typename C, typename... RefT>
        struct VirtualRangeSecondBase : VirtualRangeBase<RefT...> {
            virtual C &get() = 0;
        };

        template <typename C, typename Reader, typename Writer, typename... RefT>
        struct VirtualRangeImpl : VirtualRangeSecondBase<std::remove_reference_t<C>, RefT...> {

            using It = decltype(std::declval<C>().begin());
            using Sentinel = decltype(std::declval<C>().end());
            using IteratorImpl = __generic_impl__::VirtualIteratorImpl<It, Sentinel, Reader, Writer, RefT...>;

            static constexpr bool sCanInsert = requires(C &c) {
                emplace(c, c.end());
            };

            VirtualRangeImpl(C &&c)
                : mContainer(std::forward<C>(c))
            {
            }

            VirtualIterator<RefT...> begin(std::shared_ptr<VirtualRangeBase<RefT...>> self) override
            {
                return { std::make_unique<IteratorImpl>(mContainer.begin(), mContainer.end(), std::move(self)) };
            }

            VirtualIterator<RefT...> insert(const VirtualIterator<RefT...> &where, std::shared_ptr<VirtualRangeBase<RefT...>> self) override
            {
                if constexpr (sCanInsert) {
                    VirtualIteratorBase<RefT...> *innerIt = where.get();
                    assert(dynamic_cast<IteratorImpl *>(innerIt));
                    auto it = emplace(mContainer, static_cast<IteratorImpl *>(innerIt)->get());
                    return { std::make_unique<IteratorImpl>(it, mContainer.end(), self) };
                } else {
                    throw 0;
                }
            }

            VirtualIterator<RefT...> insert(const VirtualSentinel &where, std::shared_ptr<VirtualRangeBase<RefT...>> self) override
            {
                if constexpr (sCanInsert) {
                    auto it = emplace(mContainer, mContainer.end());
                    return { std::make_unique<IteratorImpl>(it, mContainer.end(), self) };
                } else {
                    throw 0;
                }
            }

            C &get() override
            {
                return mContainer;
            }

            bool isCopying() const override
            {
                return Reader::template isCopying<std::ranges::range_reference_t<C>>();
            }

            bool isReference() const override
            {
                if constexpr (std::ranges::borrowed_range<C> || Concepts::InstanceOf<std::ranges::range_value_t<C>, std::reference_wrapper>)
                    return true;
                else if constexpr (requires { mContainer.isReference(); })
                    return mContainer.isReference();
                else
                    return false;
            }

            bool canInsert() const override
            {
                return sCanInsert;
            }

        private:
            C mContainer;
        };

    }

    template <typename ReaderDefault, typename WriterDefault, typename... RefT>
    struct VirtualRange {

        template <Concepts::DecayedNoneOf<VirtualRange<ReaderDefault, WriterDefault, RefT...>> C, typename Reader = ReaderDefault, typename Writer = WriterDefault>
        explicit VirtualRange(C &&c, type_holder_t<Reader> = {}, type_holder_t<Writer> = {})
            : mRange(std::make_shared<__generic_impl__::VirtualRangeImpl<C, Reader, Writer, RefT...>>(std::forward<C>(c)))
        {
        }

        VirtualRange(std::shared_ptr<__generic_impl__::VirtualRangeBase<RefT...>> range)
            : mRange(std::move(range))
        {
        }

        VirtualRange(const VirtualRange &) = default;
        VirtualRange(VirtualRange &&) = default;

        template <typename Reader, typename Writer, typename C>
        void assign(C &&c)
        {
            mRange = std::make_shared<__generic_impl__::VirtualRangeImpl<C, Reader, Writer, RefT...>>(std::forward<C>(c));
        }

        template <typename C>
            requires(!std::same_as<std::decay_t<C>, VirtualRange<ReaderDefault, WriterDefault, RefT...>>)
        VirtualRange &operator=(C &&c)
        {
            assign<ReaderDefault, WriterDefault>(std::forward<C>(c));
            return *this;
        }

        VirtualRange &operator=(const VirtualRange &) = default;
        VirtualRange &operator=(VirtualRange &&) = default;

        VirtualIterator<RefT...> begin() const
        {
            return mRange->begin(mRange);
        }

        VirtualSentinel end() const
        {
            return {};
        }

        VirtualIterator<RefT...> insert(const VirtualIterator<RefT...> &where)
        {
            return mRange->insert(where, mRange);
        }

        VirtualIterator<RefT...> insert(const VirtualSentinel &where)
        {
            return mRange->insert(where, mRange);
        }

        template <typename C>
        HeapObject<C, std::shared_ptr<C>> safe_cast()
        {
            __generic_impl__::VirtualRangeSecondBase<C, RefT...> *typed = dynamic_cast<__generic_impl__::VirtualRangeSecondBase<C, RefT...> *>(mRange.get());
            if (typed) {
                if (isReference()) {
                    return std::shared_ptr<C> { &typed->get(), [](C *) { } };
                } else {
                    return std::shared_ptr<C> { mRange, &typed->get() };
                }
            } else {
                std::shared_ptr<C> result = std::make_shared<C>();
                throw 0;
                return result;
            }
        }

        template <typename C>
        HeapObject<const C, std::shared_ptr<const C>> safe_cast() const
        {
            __generic_impl__::VirtualRangeSecondBase<C, RefT...> *typed = dynamic_cast<__generic_impl__::VirtualRangeSecondBase<C, RefT...> *>(mRange.get());
            if (typed) {
                if (isReference()) {
                    return std::shared_ptr<const C> { &typed->get(), [](C *) { } };
                } else {
                    return std::shared_ptr<const C> { mRange, &typed->get() };
                }
            } else {
                std::shared_ptr<C> result = std::make_shared<C>();

                throw 0;
                return std::shared_ptr<const C> { result };
            }
        }

        template <typename C>
        C &unsafe_cast()
        {
            return dynamic_cast<__generic_impl__::VirtualRangeSecondBase<C, RefT...> *>(mRange.get())->get();
        }

        template <typename C>
        const C &unsafe_cast() const
        {
            return dynamic_cast<__generic_impl__::VirtualRangeSecondBase<C, RefT...> *>(mRange.get())->get();
        }

        bool isCopying() const
        {
            return mRange->isCopying();
        }

        bool isReference() const
        {
            return mRange->isReference();
        }

        bool canInsert() const
        {
            return mRange->canInsert();
        }

        bool operator==(const VirtualRange &other) const
        {
            throw "TODO";
            return false;
            // return std::equal(begin(), end(), other.begin(), other.end());
        }

    private:
        std::shared_ptr<__generic_impl__::VirtualRangeBase<RefT...>> mRange;
    };

}
}