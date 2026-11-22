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
    template <typename... Ts>
    using GetFront = detail::FrontTraits<Ts...>::Type;

    template <typename SrcTup, template <typename...> typename TargetTmpl>
    using BindTupTo = detail::TupTraits<SrcTup, TargetTmpl>::Bound;
}
