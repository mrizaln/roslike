#pragma once

#include "roslike/topic.hpp"

#include <tuple>
#include <utility>

namespace roslike
{
    template <typename... Ts>
        requires (sizeof...(Ts) > 0)
    class Pub
    {
    public:
        explicit Pub(Topic<Ts>&... topics)
            : m_topics{ topics... }
        {
        }

        bool publish(Ts&&... msg)
            requires (sizeof...(Ts) == 1)
        {
            return std::get<0>(m_topics).send(std::move(msg)...);
        }

        bool publish(std::variant<Ts...>&& msg)
            requires (sizeof...(Ts) > 1)
        {
            auto publish = [&]<std::size_t I> {
                if (msg.index() == I) {
                    std::get<I>(m_topics).send(std::move(std::get<I>(msg)));
                    return 1;
                };
                return 0;
            };

            auto handler = [&]<std::size_t... Is>(std::index_sequence<Is...>) {
                return (publish.template operator()<Is>() + ...);
            };

            return handler(std::index_sequence_for<Ts...>{}) != 0;
        }

    private:
        using Topics = std::tuple<Topic<Ts>&...>;

        Topics m_topics;
    };

}
