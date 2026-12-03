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
     * @brief Represent an event that a user can publish or subscribe.
     */
    template <typename T>
    class Topic : public TopicBase
    {
    public:
        static constexpr std::size_t ringbuf_capacity = 1024;

        Topic()
            : m_state{ std::make_shared<State<T>>(ringbuf_capacity) }
        {
        }

        void close() override
        {

            auto targets = std::vector<Target>{};

            {
                auto lock = std::scoped_lock{ m_state->mutex };

                if (m_state->closed) {
                    return;
                }

                m_state->closed = true;
                targets         = collect_targets(lock);
                m_state->listeners.clear();
            }

            notify_all(targets);
        }

        /// return false when channel closed
        bool send(T&& data)
        {
            auto message = std::make_shared<const T>(std::move(data));
            auto targets = std::vector<Target>{};

            {
                auto lock = std::scoped_lock{ m_state->mutex };
                if (m_state->closed) {
                    return false;
                }

                m_state->buf.push_back(std::move(message));
                ++m_state->sent_count;

                targets = collect_targets(lock);
            }

            notify_all(targets);
            return true;
        }

        // The cursor only observes messages sent after this call.
        Cursor<T> attach(const std::shared_ptr<Waiter>& waiter, Slot slot)
        {
            auto next_sequence = std::uint64_t{};
            auto closed        = false;

            {
                auto lock     = std::scoped_lock{ m_state->mutex };
                next_sequence = m_state->sent_count;
                closed        = m_state->closed;

                if (!closed) {
                    m_state->listeners.emplace_back(waiter, slot);
                }
            }

            if (closed) {
                waiter->notify(slot);
            }

            return Cursor{ m_state, next_sequence };
        }

        void detach(const Waiter& waiter, Slot slot)
        {
            auto lock = std::scoped_lock{ m_state->mutex };

            std::erase_if(m_state->listeners, [&](const Listener& l) {
                return l.waiter.lock().get() == &waiter && l.slot == slot;
            });
        }

    private:
        std::vector<Target> collect_targets(std::scoped_lock<std::mutex>&)
        {
            auto targets = std::vector<Target>{};
            std::erase_if(m_state->listeners, [&](const Listener& listener) {
                if (auto waiter = listener.waiter.lock(); !waiter) {
                    return true;
                } else {
                    targets.emplace_back(std::move(waiter), listener.slot);
                    return false;
                }
            });
            return targets;
        }

        void notify_all(std::span<const Target> targets)
        {
            for (const auto& [waiter, slot] : targets) {
                waiter->notify(slot);
            }
        }

    private:
        std::shared_ptr<State<T>> m_state;
    };
}
