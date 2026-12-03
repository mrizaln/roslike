#pragma once

#include "roslike/pub.hpp"
#include "roslike/sub.hpp"
#include "roslike/util.hpp"

#include <cstddef>
#include <memory>
#include <typeindex>
#include <unordered_map>

namespace roslike
{
    // TODO: maybe RAII? -> auto unsubscribe
    struct CallbackHandle
    {
        std::size_t id;
    };

    class Registry
    {
    public:
        ~Registry()
        {
            for (auto& [_, topic] : m_topics) {
                topic->close();
            }
        }

        template <typename... Ts>
        Pub<Ts...> create_pub()
        {
            return Pub{ find_or_create_topic<Ts>()... };
        }

        template <typename... Ts>
        Sub<Ts...> create_sub()
        {
            return Sub{ find_or_create_topic<Ts>()... };
        }

        template <typename Tup>
        util::BindTupTo<Tup, Pub> create_pub_tuple()
        {
            auto handler = [this]<std::size_t... I>(std::index_sequence<I...>) {
                return Sub{ find_or_create_topic<std::tuple_element_t<I, Tup>>()... };
            };
            return handler(std::make_index_sequence<std::tuple_size_v<Tup>>{});
        }

        template <typename Tup>
        util::BindTupTo<Tup, Sub> create_sub_tuple()
        {
            auto handler = [this]<std::size_t... I>(std::index_sequence<I...>) {
                return Sub{ find_or_create_topic<std::tuple_element_t<I, Tup>>()... };
            };
            return handler(std::make_index_sequence<std::tuple_size_v<Tup>>{});
        }

        template <typename T, typename Fn>
            requires std::invocable<Fn, T>
        CallbackHandle subscribe(Fn&& fn)
        {
            // TODO: impl
        }

        void unsubscribe(CallbackHandle token)
        {
            // TODO: impl
        }

    private:
        using TopicsTable = std::unordered_map<std::type_index, std::unique_ptr<TopicBase>>;

        template <typename T>
        Topic<T>& find_or_create_topic()
        {
            auto lock = std::scoped_lock{ m_topics_mutex };

            auto found = m_topics.find(typeid(T));
            if (found == m_topics.end()) {
                auto topic   = std::make_unique<Topic<T>>();
                auto [it, _] = m_topics.emplace(typeid(T), std::move(topic));
                found        = it;
            }

            return *static_cast<Topic<T>*>(found->second.get());
        }

        std::mutex  m_topics_mutex;
        TopicsTable m_topics;

        // TODO: how's the callback table and waiter?
    };
}
