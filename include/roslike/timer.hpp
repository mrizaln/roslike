#pragma once

#include <chrono>
#include <condition_variable>
#include <mutex>
#include <stop_token>

namespace roslike
{
    class Timer
    {
    public:
        /// Returns true if the full duration elapsed, false if stop was requested.
        template <typename Rep, typename Period>
        [[nodiscard]] bool sleep_for(std::chrono::duration<Rep, Period> duration, std::stop_token stop_token)
        {
            auto lock = std::unique_lock{ m_mutex };
            m_wakeup.wait_for(lock, stop_token, duration, [] { return false; });
            return !stop_token.stop_requested();
        }

        /// Returns true if the deadline was reached, false if stop was requested.
        template <typename Clock, typename Duration>
        [[nodiscard]] bool sleep_until(
            std::chrono::time_point<Clock, Duration> deadline,
            std::stop_token                          stop_token
        )
        {
            auto lock = std::unique_lock{ m_mutex };
            m_wakeup.wait_until(lock, stop_token, deadline, [] { return false; });
            return !stop_token.stop_requested();
        }

    private:
        std::mutex                  m_mutex;
        std::condition_variable_any m_wakeup;
    };
}
