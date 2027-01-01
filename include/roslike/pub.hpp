#pragma once

#include "roslike/core/topic.hpp"

#include <tuple>
#include <utility>

namespace roslike
{
    /**
     * @brief Publisher interface of a Topic of message Ts.
     *
     * The parameter types of this template must be unique.
     *
     * The instance is put into inactive state when moved-from.
     */
    template <core::Msg... Ts>
        requires (sizeof...(Ts) > 0) and meta::Uniq<Ts...>
    class Pub
    {
    public:
        /**
         * @brief Create a new Publisher interface from topics.
         *
         * @param topics List of `Topic` of certain types.
         *
         * The types inside each of the `Topic` must be unique.
         */
        explicit Pub(core::Topic<Ts>&... topics)
            : m_topics{ topics... }
        {
        }

        /**
         * @brief Publish a message to subscribers.
         *
         * @param msg Message to send.
         *
         * @return True if the channel of the `Topic` is still open, false otherwise.
         *
         * @throw When the instance is inactive.
         */
        [[nodiscard]] bool publish(Ts&&... msg)
            requires (sizeof...(Ts) == 1)
        {
            return std::get<0>(m_topics).send(std::move(msg)...);
        }

        /**
         * @brief Publish a message to subscribers.
         *
         * @param msg Message to send.
         *
         * @return True if the channel of the `Topic` is still open, false otherwise.
         *
         * @throw When the instance is inactive.
         */
        [[nodiscard]] bool publish(std::variant<Ts...>&& msg)
            requires (sizeof...(Ts) > 1)
        {
            auto publish = [&]<std::size_t I> {
                if (msg.index() == I) {
                    return std::get<I>(m_topics).send(std::move(std::get<I>(msg)));
                };
                return false;
            };

            auto handler = [&]<std::size_t... Is>(std::index_sequence<Is...>) {
                return (publish.template operator()<Is>() or ...);
            };

            return handler(std::index_sequence_for<Ts...>{});
        }

        [[nodiscard]] bool active() const
        {
            auto handler = [&]<std::size_t... Is>(std::index_sequence<Is...>) {
                return (std::get<Is>(m_topics).active() and ...);
            };
            return handler(std::index_sequence_for<Ts...>{});
        }

    private:
        using Topics = std::tuple<core::Topic<Ts>...>;

        Topics m_topics;
    };

}
