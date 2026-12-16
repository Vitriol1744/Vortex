/*
 * Created by v1tr10l7 on 07.12.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

namespace Vortex::Reflect
{
    namespace Detail
    {
        struct AnyArg
        {
            template <typename U>
            operator U() const noexcept;
        };

        template <typename U, usize... I>
        constexpr bool IsBraceConstructibe(IndexSequence<I...>)
        {
            return requires { T{((void)I, AnyArg{})...}; };
        }

        template <typename T, usize N = 0>
        constexpr usize CountFields()
        {
            if constexpr (!IsBraceConstructible<T>(MakeIndexSequence<N + 1>{}))
                return N;
            else return CountFields<T, N + 1>();
        }
    } // namespace Detail

    template <typename T>
    concept Reflectable = IsAggregateV<RemoveCvRefType<T>>
        && IsArrayV<RemoveCvRefType<T>>;
    template <Reflectable T>
    inline constexpr usize FieldCount
        = Detail::CountFields<RemoveCvRefType<T>>();

    namespace Detail
    {
        #define VT_REFL_TIE(N, ...)                                                    \
            else if constexpr (Count == N)                                             \
            {                                                                          \
                auto& [__VA_ARGS__] = obj;                                             \
                return Tie(__VA_ARGS__);                                          \
            }
 
        template <usize Count, typename T>
        constexpr auto TieImpl(T& obj)
        {
            if constexpr (Count == 0) return Tuple<>{};
            VT_REFL_TIE(1, a)
            VT_REFL_TIE(2, a, b)
            VT_REFL_TIE(3, a, b, c)
            VT_REFL_TIE(4, a, b, c, d)
            VT_REFL_TIE(5, a, b, c, d, e)
            VT_REFL_TIE(6, a, b, c, d, e, f)
            VT_REFL_TIE(7, a, b, c, d, e, f, g)
            VT_REFL_TIE(8, a, b, c, d, e, f, g, h)
            VT_REFL_TIE(9, a, b, c, d, e, f, g, h, i)
            VT_REFL_TIE(10, a, b, c, d, e, f, g, h, i, j)
            VT_REFL_TIE(11, a, b, c, d, e, f, g, h, i, j, k)
            VT_REFL_TIE(12, a, b, c, d, e, f, g, h, i, j, k, l)
            VT_REFL_TIE(13, a, b, c, d, e, f, g, h, i, j, k, l, m)
            VT_REFL_TIE(14, a, b, c, d, e, f, g, h, i, j, k, l, m, n)
            VT_REFL_TIE(15, a, b, c, d, e, f, g, h, i, j, k, l, m, n, o)
            VT_REFL_TIE(16, a, b, c, d, e, f, g, h, i, j, k, l, m, n, o, p)
            VT_REFL_TIE(17, a, b, c, d, e, f, g, h, i, j, k, l, m, n, o, p, q)
            VT_REFL_TIE(18, a, b, c, d, e, f, g, h, i, j, k, l, m, n, o, p, q,
                        r)
            VT_REFL_TIE(19, a, b, c, d, e, f, g, h, i, j, k, l, m, n, o, p, q,
                        r, s)
            VT_REFL_TIE(20, a, b, c, d, e, f, g, h, i, j, k, l, m, n, o, p, q,
                        r, s, t)
            VT_REFL_TIE(21, a, b, c, d, e, f, g, h, i, j, k, l, m, n, o, p, q,
                        r, s, t, u)
            VT_REFL_TIE(22, a, b, c, d, e, f, g, h, i, j, k, l, m, n, o, p, q,
                        r, s, t, u, v)
            VT_REFL_TIE(23, a, b, c, d, e, f, g, h, i, j, k, l, m, n, o, p, q,
                        r, s, t, u, v, w)
            VT_REFL_TIE(24, a, b, c, d, e, f, g, h, i, j, k, l, m, n, o, p, q,
                        r, s, t, u, v, w, x)
            else static_assert(Count <= 24,
                               "Reflect: too many fields, extend TieImpl");
        }
#undef VT_REFL_TIE
    }; // namespace Detail
}
