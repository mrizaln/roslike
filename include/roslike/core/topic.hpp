#pragma once

#include "roslike/core/cursor.hpp"
#include "roslike/core/state.hpp"

#include <cstdint>
#include <memory>
#include <mutex>

namespace roslike
{
    class Registry;
}

namespace roslike::core
{
    class TopicBase
    {
    public:
        virtual ~TopicBase() = default;
        virtual void close() = 0;
    };

    /**
     * @brief Represent a channel connecting multiple publishers and subscribers exchanging messages of T.
     *
     * The purpose of Topic is to be a center piece of communication between multiple users that want to
     * exchange messages without knowing each other. It maintains a list of listeners that will be notified
     * whenever a publisher publishes a message of T.
     *
     * `Topic` is a copyable handle to one channel, with each share the ownership of it.
     *
     * `Topic` is put into inactive state when moved-from, on which the instance is unusable.
     */
    template <Msg T>
    class Topic final : public TopicBase
    {
    public:
        friend class ::roslike::Registry;

        /**
         * @brief Close the channel for this `Topic`.
         *
         * Close will do nothing on an inactive `Topic`.
         */
        void close() override
        {
            if (not active()) {
                return;
            }

            auto lock = std::scoped_lock{ m_state->mutex };
            if (m_state->closed) {
                return;
            }

            m_state->closed = true;
            notify_all(lock);

            m_state->notifiers.clear();
        }

        /**
         * @brief Queue a new message to this `Topic` then notify waiters about it.
         *
         * @param data The message to be queued.
         *
         * @return False when channel closed, true otherwise.
         *
         * @throw When the instance is inactive.
         */
        bool send(T&& data)
        {
            if (not active()) {
                throw std::runtime_error{ "Topic is inactive" };
            }

            auto message = std::make_shared<const T>(std::move(data));
            auto lock    = std::scoped_lock{ m_state->mutex };

            if (m_state->closed) {
                return false;
            }

            m_state->buf.push_back(std::move(message));
            ++m_state->sent_count;

            notify_all(lock);
            return true;
        }

        /**
         * @brief Attach a waiter to notify when messages published to this `Topic`.
         *
         * @param waiter Waiter instance the `Topic` will notify whenever a message published.
         * @param slot The slot to notify on the waiter.
         *
         * @return A view to the message queue stored inside this `Topic`.
         *
         * @throw When the instance is inactive.
         *
         * The cursor only observes messages sent after this call.
         */
        Cursor<T> attach(const std::shared_ptr<Waiter>& waiter, Slot slot)
        {
            if (not active()) {
                throw std::runtime_error{ "Topic is inactive" };
            }

            auto next_sequence = std::uint64_t{};
            auto closed        = false;

            {
                auto lock     = std::scoped_lock{ m_state->mutex };
                next_sequence = m_state->sent_count;
                closed        = m_state->closed;

                if (not closed) {
                    m_state->notifiers.emplace_back(waiter, slot);
                }
            }

            if (closed) {
                waiter->notify(slot);
            }

            return Cursor{ m_state, next_sequence };
        }

        /**
         * @brief Detach a waiter with specified slot from notify list.
         *
         * @param waiter Waiter instance to be removed.
         * @param slot The slot of the waiter to be removed.
         *
         * @throw When the instance is inactive.
         */
        void detach(const Waiter& waiter, Slot slot)
        {
            if (not active()) {
                throw std::runtime_error{ "Topic is inactive" };
            }

            auto lock = std::scoped_lock{ m_state->mutex };
            std::erase_if(m_state->notifiers, [&](const Notifier& n) { return n.is_same(waiter, slot); });
        }

        [[nodiscard]] bool active() const { return m_state != nullptr; }

    private:
        /**
         * @brief Create a new `Topic` with specified queue capacity.
         *
         * @param ringbuf_capacity Maximum number of backlog for messages to be sent to subscribers.
         */
        Topic(std::size_t ringbuf_capacity)
            : m_state{ std::make_shared<State<T>>(ringbuf_capacity) }
        {
        }

        /**
         * @brief Notify all subscribers.
         *
         * Notify under lock so that no stale notifications.
         */
        void notify_all(std::scoped_lock<std::mutex>&)
        {
            std::erase_if(m_state->notifiers, [](const Notifier& n) { return not n.try_notify(); });
        }

        std::shared_ptr<State<T>> m_state;
    };
}
