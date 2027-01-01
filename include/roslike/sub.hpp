#pragma once

#include "roslike/core/topic.hpp"
#include "roslike/meta.hpp"

#include <optional>

namespace roslike
{
    /**
     * @brief Subscriber interface of a `Topic` of message Ts.
     *
     * The parameter tpyes of this template must be unique and contain 1 or more types.
     *
     * The instance will be put on an inactive state if it is moved-from. At that point, the instance is
     * unusable.
     */
    template <core::Msg... Ts>
        requires (sizeof...(Ts) > 0) and meta::Uniq<Ts...>
    class Sub
    {
    public:
        /**
         * @brief Create a new Subscriber interface from topics.
         *
         * @param topics List of `Topic` of certain types.
         *
         * The types inside each of the `Topic` must be unique.
         */
        Sub(core::Topic<Ts>&... topics)
            : Sub{ std::index_sequence_for<Ts...>{}, topics... }
        {
        }

        Sub(Sub&&)            = default;
        Sub& operator=(Sub&&) = default;

        /**
         * The semantics of making a copy of `Sub` is not entirely clear. `Sub`, semantically only makes
         * sense to be owned by one consumer, thus a default copy behavior is violating that contract. But,
         * a proper copy operation is expensive as the operation needs to create a new `Waiter` and `Cursor`s
         * and then attach the new `Waiter`'s slots to each `Topic` being `Sub`-ed. Allowing that in an
         * inncocent looking syntax is not acceptable.
         *
         * Instead of copying, create a new `Sub` from `Registry` instead, using `Registry::create_sub()`
         * function.
         */

        Sub(const Sub&)            = delete;
        Sub& operator=(const Sub&) = delete;

        /**
         * @brief Block the thread of the caller to wait for new message.
         *
         * @param stop_token Token for cooperative cancellation.
         *
         * @return A `Recv` object containing message from publisher or close notification, or `std::nullopt`
         * when stop is requested.
         *
         * @throw When the instance is inactive.
         */
        std::optional<core::Recv<meta::GetFront<Ts...>>> wait(std::stop_token stop_token)
            requires (sizeof...(Ts) == 1)
        {
            if (not active()) {
                throw std::runtime_error{ "Sub is inactive" };
            }

            while (const auto slot = m_waiter->wait(stop_token)) {
                if (auto msg = poll(*slot, std::index_sequence_for<Ts...>{})) {
                    return std::move(std::get<0>(std::move(msg).value().variant));
                }
            }
            return std::nullopt;
        }

        /**
         * @brief Try getting a new pending message from `Topic` queue if any without blocking the thread.
         *
         * @return A `Recv` object containing message from publisher or close notification, or `std::nullopt`
         * when there is no message yet.
         *
         * @throw When the instance is inactive.
         */
        [[nodiscard]] std::optional<core::Recv<meta::GetFront<Ts...>>> try_receive()
            requires (sizeof...(Ts) == 1)
        {
            if (not active()) {
                throw std::runtime_error{ "Sub is inactive" };
            }

            // hint from waiter may be stale (empty, already consumed), thus the while loop
            while (const auto slot = m_waiter->try_take()) {
                if (auto msg = poll(*slot, std::index_sequence_for<Ts...>{})) {
                    return std::move(std::get<0>(std::move(msg).value().variant));
                }
            }
            return std::nullopt;
        }

        /**
         * @brief Block the thread of the caller to wait for new message.
         *
         * @param stop_token Token for cooperative cancellation.
         *
         * @return A `MultiRecv` object containing message from publisher, or `std::nullopt` when stop is
         * requested.
         *
         * @throw When the instance is inactive.
         */
        [[nodiscard]] std::optional<core::MultiRecv<Ts...>> wait(std::stop_token stop_token)
            requires (sizeof...(Ts) > 1)
        {
            if (not active()) {
                throw std::runtime_error{ "Sub is inactive" };
            }

            while (const auto slot = m_waiter->wait(stop_token)) {
                if (auto msg = poll(*slot, std::index_sequence_for<Ts...>{})) {
                    return msg;
                }
            }
            return std::nullopt;
        }

        /**
         * @brief Try getting a new pending message from `Topic` queue if any.
         *
         * @return A `MultiRecv` object containing message from publisher or `std::nullopt` when there is no
         * message yet.
         *
         * @throw When the instance is inactive.
         */
        [[nodiscard]] std::optional<core::MultiRecv<Ts...>> try_receive()
            requires (sizeof...(Ts) > 1)
        {
            if (not active()) {
                throw std::runtime_error{ "Sub is inactive" };
            }

            // hint from waiter may be stale (empty, already consumed), thus the while loop
            while (const auto slot = m_waiter->try_take()) {
                if (auto msg = poll(*slot, std::index_sequence_for<Ts...>{})) {
                    return msg;
                }
            }
            return std::nullopt;
        }

        [[nodiscard]] bool active() const { return m_waiter != nullptr; }

    private:
        using Cursors = std::tuple<core::Cursor<Ts>...>;

        template <std::size_t... Is>
        Sub(std::index_sequence<Is...>, core::Topic<Ts>&... topics)
            : m_waiter{ std::make_shared<core::Waiter>(sizeof...(topics)) }
            , m_cursors{ topics.attach(m_waiter, core::Slot{ Is })... }
        {
        }

        template <std::size_t I>
        std::optional<core::MultiRecv<Ts...>> poll_one()
        {
            auto result = std::get<I>(m_cursors).try_receive(*m_waiter, core::Slot{ I });
            if (not result) {    // stale hint, no message, read again
                return std::nullopt;
            }
            return core::MultiRecv<Ts...>{ std::move(result).value() };
        }

        template <std::size_t... Is>
        std::optional<core::MultiRecv<Ts...>> poll(core::Slot slot, std::index_sequence<Is...>)
        {
            auto message = std::optional<core::MultiRecv<Ts...>>{};
            ((slot.index() == Is && (message = poll_one<Is>(), true)) || ...);
            return message;
        }

        std::shared_ptr<core::Waiter> m_waiter;
        Cursors                       m_cursors;
    };
}
