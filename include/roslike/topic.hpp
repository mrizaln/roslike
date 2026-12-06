#pragma once

#include "roslike/cursor.hpp"
#include "roslike/state.hpp"

#include <cstdint>
#include <memory>
#include <mutex>
#include <span>
#include <vector>

namespace roslike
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
     */
    template <typename T>
    class Topic : public TopicBase
    {
    public:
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
         * @brief Close the channel for this `Topic`.
         */
        void close() override
        {
            auto notifiers = std::vector<PinnedNotifier>{};

            {
                auto lock = std::scoped_lock{ m_state->mutex };
                if (m_state->closed) {
                    return;
                }

                m_state->closed = true;
                notifiers       = collect_notifiers(lock);
                m_state->notifiers.clear();
            }

            notify_all(notifiers);
        }

        /**
         * @brief Queue a new message to this `Topic` then notify waiters about it.
         *
         * @param data The message to be queued.
         *
         * @return False when channel closed, true otherwise.
         */
        bool send(T&& data)
        {
            auto message   = std::make_shared<const T>(std::move(data));
            auto notifiers = std::vector<PinnedNotifier>{};

            {
                auto lock = std::scoped_lock{ m_state->mutex };
                if (m_state->closed) {
                    return false;
                }

                m_state->buf.push_back(std::move(message));
                ++m_state->sent_count;
                notifiers = collect_notifiers(lock);
            }

            notify_all(notifiers);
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
         * The cursor only observes messages sent after this call.
         */
        Cursor<T> attach(const std::shared_ptr<Waiter>& waiter, Slot slot)
        {
            auto next_sequence = std::uint64_t{};
            auto closed        = false;

            {
                auto lock     = std::scoped_lock{ m_state->mutex };
                next_sequence = m_state->sent_count;
                closed        = m_state->closed;

                if (!closed) {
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
         */
        void detach(const Waiter& waiter, Slot slot)
        {
            auto lock = std::scoped_lock{ m_state->mutex };
            std::erase_if(m_state->notifiers, [&](const Notifier& n) {
                if (auto pinned = n.pin(); pinned) {
                    return pinned->same(waiter, slot);
                }
                return true;
            });
        }

    private:
        /**
         * @brief Collect dead notifiers and pin lived ones.
         *
         * @return List of live notifiers.
         */
        std::vector<PinnedNotifier> collect_notifiers(std::scoped_lock<std::mutex>&)
        {
            auto targets = std::vector<PinnedNotifier>{};
            std::erase_if(m_state->notifiers, [&](const Notifier& n) {
                if (auto pinned = n.pin(); !pinned) {
                    return true;
                } else {
                    targets.push_back(std::move(*pinned));
                    return false;
                }
            });
            return targets;
        }

        void notify_all(std::span<const PinnedNotifier> notifiers)
        {
            for (const auto& notifier : notifiers) {
                notifier.notify();
            }
        }

    private:
        std::shared_ptr<State<T>> m_state;
    };
}
