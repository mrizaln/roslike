#pragma once

#include "roslike/msg.hpp"

#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>

namespace roslike
{
    template <typename T>
    class Topic;

    template <typename T>
    class Cursor
    {
    public:
        // nullopt: stale, the hint outlived its message
        std::optional<Recv<T>> try_receive(Waiter& waiter, Slot slot)
        {
            auto result   = std::optional<Recv<T>>{};
            auto has_more = false;

            {
                auto lock = std::scoped_lock{ m_state->mutex };

                // even if closed, we need to drain the rest of the message, thus only consider close when
                // next_seq is equal to or greater than sent_count
                if (m_next_seq >= m_state->sent_count) {
                    if (m_state->closed && !m_closed_reported) {
                        m_closed_reported = true;
                        result.emplace(Recv<T>{ recv::Closed{} });
                    }
                    return result;
                }

                auto oldest_seq   = m_state->sent_count - m_state->buf.size();
                auto missed_count = std::uint64_t{ 0 };

                if (m_next_seq < oldest_seq) {
                    missed_count = oldest_seq - m_next_seq;
                    m_next_seq   = oldest_seq;
                }

                auto off = static_cast<std::size_t>(m_next_seq - oldest_seq);
                ++m_next_seq;

                result.emplace(Recv<T>{ recv::Message<T>{
                    .message      = m_state->buf.at(off),
                    .missed_count = missed_count,
                } });
                has_more = m_next_seq < m_state->sent_count or m_state->closed;
            }

            // Notification dedup may make the number of data queued in the channel more than the number of
            // notification. See: `Waiter::notify()`
            if (has_more) {
                waiter.notify(slot);
            }

            return result;
        }

    private:
        friend class Topic<T>;

        Cursor(std::shared_ptr<State<T>> state, std::uint64_t next_msg)
            : m_state{ std::move(state) }
            , m_next_seq{ next_msg }
        {
        }

        std::shared_ptr<State<T>> m_state;
        std::uint64_t             m_next_seq;
        bool                      m_closed_reported = false;
    };
}
