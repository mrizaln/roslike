#pragma once

#include <tuple>

namespace roslike::meta::detail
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

    template <typename...>
    struct PackUniqueTraits : std::true_type
    {
    };

    // inspired by: https://stackoverflow.com/a/47511516/16506263
    template <typename T, typename... Rest>
    struct PackUniqueTraits<T, Rest...>
        : std::bool_constant<(!std::is_same_v<T, Rest> && ...) && PackUniqueTraits<Rest...>::value>
    {
    };
}

namespace roslike::meta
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

    /**
     * @brief Enforce that a template parameter pack has unique types.
     */
    template <typename... Ts>
    concept Uniq = detail::PackUniqueTraits<Ts...>::value;

    /**
     * @brief Enforce that a tuple element types is unique.
     */
    template <typename T>
    concept UniqTup = BindTupTo<T, detail::PackUniqueTraits>::value;
}
