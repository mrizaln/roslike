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

    /**
     * @brief The main orchestrator of one ROS-like system.
     *
     * This class has two functions:
     * - Store `Topic`s for user to publish and/or subscribe message, long-term.
     * - Dispatcher for callback-style subscribers (not yet implemented).
     * - Service for one time event notification.
     *
     * Most of the machinery of the ROS-like system is contained within `Topic`. It stores queue for messages
     * and maintain a channel between the receiving end of `Sub` and sending end of `Pub`.
     *
     * `Pub` and `Sub` created by the instance of this class can outlive the instance itself. But, they will
     * be unusable the moment this instance is destroyed as the channel between them will be closed.
     */
    class Registry
    {
    public:
        static constexpr std::size_t default_queue_capacity = 1024;

        /**
         * @brief Create a new ROS-like system registry.
         *
         * @param queue_capacity The maximum number of messages a `Topic` can hold that hasn't been sent to
         * subscribers.
         */
        Registry(std::size_t queue_capacity = default_queue_capacity)
            : m_queue_capacity{ queue_capacity }
        {
        }

        /**
         * @brief Destroys the registry.
         *
         * In the process of destroying the registry, all topics contained within will be destroyed.
         */
        ~Registry()
        {
            for (auto& [_, topic] : m_topics) {
                topic->close();
            }
        }

        /**
         * @brief Create a new publisher interface for a `Topic` that publishes messages of Ts.
         *
         * @tparam Ts The message the user wants to publish.
         * @return A new `Pub` instance for publishing interface of said `Topic`.
         *
         * This function will automatically create a new topic if there is not exists already.
         */
        template <typename... Ts>
        Pub<Ts...> create_pub()
        {
            return Pub{ find_or_create_topic<Ts>()... };
        }

        /**
         * @brief Create a new subscriber interface for a `Topic` that subscribes messages of Ts.
         *
         * @tparam Ts The message the user wants to subscribe.
         * @return A new `Sub` instance for subscribing interface of said `Topic`.
         *
         * This function will automatically create a new topic if there is not exists already.
         */
        template <typename... Ts>
        Sub<Ts...> create_sub()
        {
            return Sub{ find_or_create_topic<Ts>()... };
        }

        /**
         * @brief Create a new publisher interface for a `Topic` that publishes messages of types contained
         * inside Tup.
         *
         * @tparam Tup A tuple containing the message the user wants to publish.
         * @return A new `Pub` instance for publishing interface of said `Topic`.
         *
         * The function acts the same as `create_pub()` except for the fact that the types used by the
         * function is a tuple, and the types for the messages are the one being used for `Topic`.
         */
        template <typename Tup>
        util::BindTupTo<Tup, Pub> create_pub_tuple()
        {
            auto handler = [this]<std::size_t... I>(std::index_sequence<I...>) {
                return Pub{ find_or_create_topic<std::tuple_element_t<I, Tup>>()... };
            };
            return handler(std::make_index_sequence<std::tuple_size_v<Tup>>{});
        }

        /**
         * @brief Create a new subscriber interface for a `Topic` that subscribes messages of types contained
         * inside Tup.
         *
         * @tparam Tup A tuple containing the message the user wants to subscribe.
         * @return A new `Sub` instance for subscribing interface of said `Topic`.
         *
         * The function acts the same as `create_sub()` except for the fact that the types used by the
         * function is a tuple, and the types for the messages are the one being used for `Topic`.
         */
        template <typename Tup>
        util::BindTupTo<Tup, Sub> create_sub_tuple()
        {
            auto handler = [this]<std::size_t... I>(std::index_sequence<I...>) {
                return Sub{ find_or_create_topic<std::tuple_element_t<I, Tup>>()... };
            };
            return handler(std::make_index_sequence<std::tuple_size_v<Tup>>{});
        }

        template <typename T, typename Fn>
            requires std::invocable<Fn, Recv<T>>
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
                auto topic   = std::make_unique<Topic<T>>(m_queue_capacity);
                auto [it, _] = m_topics.emplace(typeid(T), std::move(topic));
                found        = it;
            }

            return *static_cast<Topic<T>*>(found->second.get());
        }

        std::size_t m_queue_capacity;
        std::mutex  m_topics_mutex;
        TopicsTable m_topics;

        // TODO: how's the callback table and waiter?
    };
}
