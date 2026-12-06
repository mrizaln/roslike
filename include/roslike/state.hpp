#pragma once

#include "roslike/waiter.hpp"

#include <circbuf/circbuf.hpp>

#include <cstdint>
#include <memory>
#include <mutex>
#include <stdexcept>

namespace roslike
{
    /**
     * @brief Like `Notifier`, but it owns a shared reference to a `Waiter`.
     */
    class PinnedNotifier
    {
    public:
        friend class Notifier;

        /**
         * @brief Send notification to waiter.
         */
        void notify() const { m_waiter->notify(m_slot); }

        /**
         * @brief Check whether current instance has the same waiter and slot.
         *
         * @param waiter Waiter reference to be checked for reference equality.
         * @param slot The slot of the waiter to be checked.
         *
         * @return True when the instance has the same waiter and slot.
         */
        bool same(const Waiter& waiter, Slot slot) const
        {
            return m_waiter.get() == &waiter and m_slot == slot;
        }

    private:
        PinnedNotifier(std::shared_ptr<Waiter> waiter, Slot slot)
            : m_waiter{ std::move(waiter) }
            , m_slot{ slot }
        {
        }

        std::shared_ptr<Waiter> m_waiter;
        Slot                    m_slot;
    };

    /**
     * @brief Convenience class for grouping a notify target with its slot.
     *
     * This class is created to prevent mixing between unrelated `Waiter`s and `Slot`s. This class store a
     * weakly owned pointer to `Waiter` as this class does not dictate the lifetime of `Waiter`.
     */
    class Notifier
    {
    public:
        Notifier(const std::shared_ptr<Waiter>& waiter, Slot slot)
            : m_waiter{ waiter }
            , m_slot{ slot }
        {
        }

        /**
         * @brief Create a new owning `Notifier`.
         *
         * @return A `PinnedNotifier` when the shared pointer pointed by this instance is still alive, else
         * `std::nullopt`.
         */
        std::optional<PinnedNotifier> pin() const
        {
            if (auto waiter = m_waiter.lock(); waiter) {
                return PinnedNotifier{ std::move(waiter), m_slot };
            }
            return std::nullopt;
        }

    private:
        std::weak_ptr<Waiter> m_waiter;
        Slot                  m_slot;
    };

    /**
     * @brief Shared state shared between publishers and susbscribers.
     *
     * This instance store message queue, notifiers, and synchronization primitives for the communication
     * channel between publishers and subscribers. The message queue is implemented as a ring buffer with a
     * capacity specified one time at construction.
     */
    template <typename T>
    struct State
    {
        using Msg = std::shared_ptr<const T>;

        /**
         * @brief Create a new shared state.
         *
         * @param capacity Maximum number of backlog for messages being sent between pubslishers and
         * subscribers.
         *
         * @return Newly created State instance.
         */
        State(std::size_t capacity)
            : buf{ capacity, circbuf::BufferPolicy::ReplaceOnFull }
        {
            if (capacity == 0) {
                throw std::runtime_error{ "State message buffer capacity must be non-zero" };
            }
        }

        std::mutex            mutex;
        circbuf::CircBuf<Msg> buf;
        std::uint64_t         sent_count = 0;    // this count is used to syncrhonize cursor
        bool                  closed     = false;
        std::vector<Notifier> notifiers;
    };
}
