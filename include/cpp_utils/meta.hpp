#pragma once
#include <cstddef>
#include <type_traits>
namespace cpp_utils
{
    template < bool Expr >
    concept as_concept = Expr;
    template < typename... Ts >
    class type_list final
    {
      private:
        static inline constexpr auto empty_{ sizeof...( Ts ) == 0uz };
        template < typename Result, typename Remaining >
        struct basic_unique_impl_;
        template < typename... ResultTs >
        struct basic_unique_impl_< type_list< ResultTs... >, type_list<> > final
        {
            using type = type_list< ResultTs... >;
        };
        template < typename... ResultTs, typename T, typename... Rest >
        struct basic_unique_impl_< type_list< ResultTs... >, type_list< T, Rest... > > final
        {
            static inline constexpr auto found{ std::disjunction_v< std::is_same< T, ResultTs >... > };
            using next = std::conditional_t<
              found, basic_unique_impl_< type_list< ResultTs... >, type_list< Rest... > >,
              basic_unique_impl_< type_list< ResultTs..., T >, type_list< Rest... > > >;
            using type = typename next::type;
        };
        template < std::size_t _ = 0uz, bool = empty_ >
        struct unique_impl_;
        template < std::size_t _ >
        struct unique_impl_< _, false > final
        {
            using type = typename basic_unique_impl_< type_list<>, type_list< Ts... > >::type;
        };
        template < std::size_t _ >
        struct unique_impl_< _, true > final
        {
            using type = type_list<>;
        };
        template < template < typename... > typename Template >
        struct apply_impl_ final
        {
            using type = Template< Ts... >;
        };
      public:
        using unique = typename unique_impl_<>::type;
        template < template < typename... > typename Template >
        using apply = typename apply_impl_< Template >::type;
    };
    template < typename T >
    struct is_same_as_type_list final : std::false_type
    {};
    template < typename... Ts >
    struct is_same_as_type_list< type_list< Ts... > > final : std::true_type
    {};
    template < typename T >
    inline constexpr auto is_same_as_type_list_v{ is_same_as_type_list< T >::value };
    template < typename T >
    concept same_as_type_list = is_same_as_type_list_v< T >;
    namespace details_
    {
        template < typename... >
        struct type_list_concat_impl final
        {};
        template <>
        struct type_list_concat_impl<> final
        {
            using type = type_list<>;
        };
        template < typename... Ts >
        struct type_list_concat_impl< type_list< Ts... > > final
        {
            using type = type_list< Ts... >;
        };
        template < typename... Ts, typename... Us >
        struct type_list_concat_impl< type_list< Ts... >, type_list< Us... > > final
        {
            using type = type_list< Ts..., Us... >;
        };
        template < typename... Ts, typename... Us, typename... Ls >
            requires( sizeof...( Ls ) != 0 )
        struct type_list_concat_impl< type_list< Ts... >, type_list< Us... >, Ls... > final
        {
            using type = typename type_list_concat_impl< type_list< Ts..., Us... >, Ls... >::type;
        };
    }
    template < same_as_type_list... Lists >
    struct type_list_concat final
    {
        using type = typename details_::type_list_concat_impl< Lists... >::type;
    };
    template < same_as_type_list... Lists >
    using type_list_concat_t = typename type_list_concat< Lists... >::type;
}
