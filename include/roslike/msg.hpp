#pragma once

#include "roslike/meta.hpp"
#include <concepts>
#include <cstdint>
#include <memory>
#include <optional>
#include <variant>

namespace roslike
{
    /// All messages being used in the library must conform to this concept.
    template <typename T>
    concept Msg = std::move_constructible<T>;

    /// Messages are shared from publisher to subscribers as immutable shared message.
    template <Msg T>
    using SharedMsg = std::shared_ptr<const T>;

    namespace recv
    {
        // clang-format off
        template <typename T>
        struct Message { SharedMsg<T> content; std::uint64_t missed_count = 0; };
        struct Closed  { };
        // clang-format on
    };

    /**
     * @brief A received state from publisher.
     *
     * This struct can represent two kind of state received from publisher:
     * - Closed state
     * - Message state, which contains the message itself and the number of messages dropped from the queue
     *   between the last message received and current message.
     */
    template <Msg T>
    struct [[nodiscard]] Recv
    {
        using Status = std::variant<recv::Message<T>, recv::Closed>;

        std::optional<recv::Message<T>> to_msg()
        {
            if (auto ptr = std::get_if<recv::Message<T>>(&status); ptr) {
                return *ptr;
            }
            return std::nullopt;
        }

        std::optional<recv::Message<T>> to_msg() const
        {
            if (auto ptr = std::get_if<recv::Message<T>>(&status); ptr) {
                return *ptr;
            }
            return std::nullopt;
        }

        recv::Message<T> unwrap_msg()
        {
            if (auto ptr = std::get_if<recv::Message<T>>(&status); ptr) {
                return *ptr;
            }
            throw std::runtime_error{ "roslike::Recv: not a Message" };
        }

        recv::Message<T> unwrap_msg() const
        {
            if (auto ptr = std::get_if<recv::Message<T>>(&status); ptr) {
                return *ptr;
            }
            throw std::runtime_error{ "roslike::Recv: not a Message" };
        }

        template <typename V>
        decltype(auto) visit(V&& visitor)
        {
            return std::visit(std::forward<V>(visitor), status);
        }

        template <typename V>
        decltype(auto) visit(V&& visitor) const
        {
            return std::visit(std::forward<V>(visitor), status);
        }

        [[nodiscard]] bool is_msg() const { return std::holds_alternative<recv::Message<T>>(status); }

        Status status = recv::Closed{};
    };

    /**
     * @brief Collection of `Recv` for multiple kind of messages.
     */
    template <Msg... Ts>
        requires meta::Uniq<Ts...>
    struct [[nodiscard]] MultiRecv
    {
        template <typename V>
        decltype(auto) visit(V&& visitor)
        {
            return std::visit(std::forward<V>(visitor), variant);
        }

        template <typename V>
        decltype(auto) visit(V&& visitor) const
        {
            return std::visit(std::forward<V>(visitor), variant);
        }

        std::variant<Recv<Ts>...> variant;
    };

    /**
     * @brief Overloaded visitor helper.
     *
     * Feel free to use this for user code.
     */
    template <typename... Fs>
    struct Overload : Fs...
    {
        using Fs::operator()...;
    };
}
