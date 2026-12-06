#pragma once

#include <tuple>

namespace roslike::util::detail
{

    template <typename T, typename...>
    struct FrontTraits
    {
        using Type = T;
    };

    template <typename Tup, template <typename...> typename TargetTmpl>
    struct TupTraits;

    template <typename... Ts, template <typename...> typename TargetTmpl>
    struct TupTraits<std::tuple<Ts...>, TargetTmpl>
    {
        using Bound = TargetTmpl<Ts...>;
    };
}

namespace roslike::util
{
    /**
     * @brief Get the first type from a variadic parameter.
     */
    template <typename... Ts>
    using GetFront = detail::FrontTraits<Ts...>::Type;

    /**
     * @brief Use the types inside a `SrcTup` as parameters of `TargetTmpl`.
     */
    template <typename SrcTup, template <typename...> typename TargetTmpl>
    using BindTupTo = detail::TupTraits<SrcTup, TargetTmpl>::Bound;
}
