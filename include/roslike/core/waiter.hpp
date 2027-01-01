#pragma once

#include "roslike/core/msg.hpp"
#include "roslike/meta.hpp"

#include <condition_variable>
#include <cstddef>
#include <deque>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <stop_token>
#include <vector>

namespace roslike
{
    template <core::Msg... Ts>
        requires (sizeof...(Ts) > 0) and meta::Uniq<Ts...>
    class Sub;
}

namespace roslike::core
{
    class Waiter;

    /**
     * @brief Represent a unique position in a `Waiter` that can be notified.
     */
    class Slot
    {
    public:
        template <core::Msg... Ts>
            requires (sizeof...(Ts) > 0) and meta::Uniq<Ts...>
        friend class ::roslike::Sub;

        friend class ::roslike::core::Waiter;

        constexpr std::size_t index() const noexcept { return m_index; }

        constexpr bool operator==(const Slot&) const noexcept = default;

    private:
        explicit constexpr Slot(std::size_t index) noexcept
            : m_index(index)
        {
        }

        std::size_t m_index;
    };

    /**
     * @brief A pollable notification mechanism for messages.
     *
     * This class is used in tandem with `Topic` to able to notify subscribers about messages being published.
     * A waiter can wait on multiple `Topic`s with Each `Topic` get their own `Slot` on the waiter. The number
     * of slots a `Waiter` have can be increased after construction.
     */
    class Waiter
    {
    public:
        /**
         * @brief Create a new waiter with zero slot.
         */
        Waiter() = default;

        /**
         * @brief Create a new waiter with `slot_count` number of slots from the get-go.
         *
         * @param slot_count Number of slots to be created for the Waiter.
         */
        explicit Waiter(std::size_t slot_count)
            : m_queued_slots(slot_count, false)
        {
        }

        /**
         * @brief Create a new waiter slot.
         *
         * @return A newly created slot.
         */
        Slot add_slot()
        {
            auto lock = std::scoped_lock{ m_mutex };
            m_queued_slots.push_back(false);
            return Slot{ m_queued_slots.size() - 1 };
        }

        /**
         * @brief Notify the waiter to wake up any user that waits via `wait()` on this instance.
         *
         * @param slot The slot to be notified of the wake up.
         *
         * Notify is deduplicated for the same slot, thus there may more data queued than what appears. The
         * consumer of the associated channel to this waiter should notify the waiter if there are data
         * remains in its queue.
         */
        void notify(Slot slot)
        {
            {
                auto lock = std::scoped_lock{ m_mutex };

                if (slot.index() >= m_queued_slots.size()) {
                    throw std::runtime_error{ "slot index exceed available slots of this Waiter" };
                }

                if (m_queued_slots[slot.index()]) {
                    return;
                }
                m_queued_slots[slot.index()] = true;
                m_ready.push_back(slot);
            }

            m_signal.notify_one();
        }

        /**
         * @brief Block the calling thread to wait for any notification to arrive for this waiter.
         *
         * @param st Token for cooperative cancellation.
         *
         * @return Slot that got notified or `std::nullopt` when stop is requested.
         */
        std::optional<Slot> wait(std::stop_token st)
        {
            auto lock = std::unique_lock{ m_mutex };
            if (auto cont = m_signal.wait(lock, st, [this] { return !m_ready.empty(); }); !cont) {
                return std::nullopt;
            }
            return take_front(lock);
        }

        /**
         * @brief Try to get a new pending notified slot if any.
         *
         * @return Slot that got notified or `std::nullopt` when there isn't any.
         */
        std::optional<Slot> try_take()
        {
            auto lock = std::unique_lock{ m_mutex };
            if (m_ready.empty()) {
                return std::nullopt;
            }
            return take_front(lock);
        }

    private:
        std::optional<Slot> take_front(std::unique_lock<std::mutex>&)
        {
            auto slot = std::move(m_ready.front());
            m_ready.pop_front();
            m_queued_slots[slot.index()] = false;
            return slot;
        }

        std::mutex                  m_mutex;
        std::condition_variable_any m_signal;
        std::deque<Slot>            m_ready;
        std::vector<bool>           m_queued_slots;
    };
}
