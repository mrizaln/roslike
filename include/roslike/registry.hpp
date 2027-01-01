#pragma once

#include "roslike/dispatcher.hpp"
#include "roslike/meta.hpp"
#include "roslike/pub.hpp"
#include "roslike/sub.hpp"

#include <cstddef>
#include <memory>
#include <typeindex>
#include <unordered_map>

namespace roslike
{
    /**
     * @brief The main orchestrator of one ROS-like system.
     *
     * This class has three functions:
     * - Store `Topic`s for user to publish and/or subscribe message, long-term.
     * - Dispatcher for callback-style subscribers (not yet implemented).
     * - Service for one time event notification (not yet implemented).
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
            if (queue_capacity == 0) {
                throw std::runtime_error{ "queue capacity can't be zero" };
            }
        }

        /**
         * @brief Close every topic, then drain and stop the dispatcher thread.
         *
         * `Pub`s created from this registry return false from `publish` afterwards. `Sub`s and callback
         * subscriptions both drain their pending messages and then receive `Closed`.
         */
        ~Registry()
        {
            for (auto& [_, topic] : m_topics) {
                topic->close();
            }
        }

        Registry(Registry&&)            = delete;
        Registry& operator=(Registry&&) = delete;

        Registry(const Registry&)            = delete;
        Registry& operator=(const Registry&) = delete;

        /**
         * @brief Create a new publisher interface for a `Topic` that publishes messages of Ts.
         *
         * @tparam Ts The message the user wants to publish.
         * @return A new `Pub` instance for publishing interface of said `Topic`.
         *
         * This function will automatically create a new topic if it does not exist already.
         */
        template <core::Msg... Ts>
            requires meta::Uniq<Ts...>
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
         * This function will automatically create a new topic if it does not exist already.
         */
        template <core::Msg... Ts>
            requires meta::Uniq<Ts...>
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
        template <meta::UniqTup Tup>
        meta::BindTupTo<Tup, Pub> create_pub_tuple()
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
        template <meta::UniqTup Tup>
        meta::BindTupTo<Tup, Sub> create_sub_tuple()
        {
            auto handler = [this]<std::size_t... I>(std::index_sequence<I...>) {
                return Sub{ find_or_create_topic<std::tuple_element_t<I, Tup>>()... };
            };
            return handler(std::make_index_sequence<std::tuple_size_v<Tup>>{});
        }

        /**
         * @brief Register a callback to be invoked on the registry's dispatcher thread for each message of T.
         *
         * @param fn Callable taking `Recv<T>`. It runs on the dispatcher thread, so it must not block: one
         * thread serves every callback in the registry. A throwing callback terminates the program.
         *
         * @return The registration handle. Destroying it unsubscribes, and the destructor returns only after
         * the callback is guaranteed not to be running. It is safe to destroy it from inside the callback
         * itself.
         *
         * Callbacks observe the same shutdown sequence as a `Sub`: when the registry is destroyed, its topics
         * are closed, the dispatcher delivers every message still pending for the callback, then `Closed`
         * once, and only then does the dispatcher thread exit. `~Registry` blocks until that is done, so a
         * callback that blocks also blocks shutdown.
         *
         * A subscription that outlives the registry is inert: it receives nothing, and destroying it does
         * nothing.
         */
        template <core::Msg T, typename Fn>
            requires std::invocable<Fn, core::Recv<T>>
        SubHandle subscribe(Fn&& fn)
        {
            auto& topic = find_or_create_topic<T>();
            return m_dispatcher->subscribe(topic, std::forward<Fn>(fn));
        }

    private:
        using TopicsTable = std::unordered_map<std::type_index, std::unique_ptr<core::TopicBase>>;

        template <core::Msg T>
        core::Topic<T>& find_or_create_topic()
        {
            auto lock = std::scoped_lock{ m_topics_mutex };

            auto found = m_topics.find(typeid(T));
            if (found == m_topics.end()) {
                auto topic   = std::unique_ptr<core::Topic<T>>{ new core::Topic<T>{ m_queue_capacity } };
                auto [it, _] = m_topics.emplace(typeid(T), std::move(topic));
                found        = it;
            }

            return *static_cast<core::Topic<T>*>(found->second.get());
        }

        std::size_t m_queue_capacity;
        std::mutex  m_topics_mutex;
        TopicsTable m_topics;

        std::shared_ptr<Dispatcher> m_dispatcher;
        std::jthread                m_dispatcher_thread;
    };
}
