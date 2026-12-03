#pragma once

#include <condition_variable>
#include <cstddef>
#include <deque>
#include <mutex>
#include <optional>
#include <stop_token>
#include <vector>

namespace roslike
{
    class Slot
    {
    public:
        template <typename... Ts>
            requires (sizeof...(Ts) > 0)
        friend class Sub;

        friend class Waiter;

        constexpr std::size_t index() const noexcept { return m_index; }

        constexpr bool operator==(const Slot&) const noexcept = default;

    private:
        explicit constexpr Slot(std::size_t index) noexcept
            : m_index(index)
        {
        }

        std::size_t m_index;
    };

    class Waiter
    {
    public:
        explicit Waiter(std::size_t slot_count)
            : m_queued(slot_count, false)
        {
        }

        /// Notify is deduplicated for the same slot, thus there may more data queued than what appears. The
        /// consumer of the associated channel to this waiter should notify the waiter if there are data
        /// remains in its queue.
        void notify(Slot slot)
        {
            {
                auto lock = std::scoped_lock{ m_mutex };
                if (m_queued[slot.index()]) {
                    return;
                }
                m_queued[slot.index()] = true;
                m_ready.push_back(slot);
            }

            m_signal.notify_one();
        }

        // nullopt: stop requested. Single waiting thread.
        std::optional<Slot> wait(std::stop_token st)
        {
            auto lock = std::unique_lock{ m_mutex };
            if (auto cont = m_signal.wait(lock, st, [this] { return !m_ready.empty(); }); !cont) {
                return std::nullopt;
            }
            return take_front(lock);
        }

        // nullopt: nothing pending right now.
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
            m_queued[slot.index()] = false;
            return slot;
        }

        std::mutex                  m_mutex;
        std::condition_variable_any m_signal;
        std::deque<Slot>            m_ready;
        std::vector<bool>           m_queued;
    };
}
