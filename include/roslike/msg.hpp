#pragma once

#include "roslike/state.hpp"

#include <cstdint>
#include <optional>
#include <variant>

namespace roslike
{
    namespace recv
    {
        // clang-format off
        template <typename T>
        struct Message { typename State<T>::Msg message; std::uint64_t missed_count = 0; };
        struct Closed  { };
        // clang-format on
    };

    template <typename T>
    struct Recv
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

        Status status = recv::Closed{};
    };

    template <typename... Ts>
    struct MultiRecv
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

    template <typename... Fs>
    struct Overload : Fs...
    {
        using Fs::operator()...;
    };
}
