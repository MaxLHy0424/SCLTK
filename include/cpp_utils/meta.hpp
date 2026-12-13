#pragma once
#include <array>
#include <concepts>
#include <cstddef>
#include <iterator>
#include <tuple>
#include <type_traits>
#include <utility>
namespace cpp_utils
{
    template < std::regular_invocable auto Func >
        requires requires {
            { Func().begin() } -> std::forward_iterator;
            { Func().size() } -> std::convertible_to< std::size_t >;
            { *Func().begin() } -> std::convertible_to< typename decltype( Func() )::value_type >;
        }
    [[nodiscard]] inline consteval auto invoke_to_array() noexcept
    {
        using value_type = typename decltype( Func() )::value_type;
        constexpr auto len{ Func().size() };
        auto temp{ Func() };
        return [ & ]< std::size_t... Is >( const std::index_sequence< Is... > )
        {
            return std::array< value_type, len >{ *std::next( temp.begin(), Is )... };
        }( std::make_index_sequence< len >{} );
    }
    template < bool Expr >
    concept as_concept = Expr;
    struct error_type final
    {
        auto operator=( const error_type& ) -> error_type&     = delete;
        auto operator=( error_type&& ) noexcept -> error_type& = delete;
        error_type()                                           = delete;
        error_type( const error_type& )                        = delete;
        error_type( error_type&& ) noexcept                    = delete;
        ~error_type() noexcept                                 = delete;
    };
    template < typename T >
    concept common_type = !std::same_as< std::decay_t< T >, error_type >;
    template < common_type... Ts >
    class type_list final
    {
      private:
        static inline constexpr auto size_{ sizeof...( Ts ) };
        static inline constexpr auto empty_{ size_ == 0uz };
        template < typename... Us >
        static consteval auto as_type_list_( std::tuple< Us... > ) noexcept -> type_list< Us... >;
        template < typename U >
        struct is_same_type_ final
        {
            template < typename T >
            using predicate = std::is_same< T, U >;
        };
        template < template < typename > typename Pred, std::size_t I >
        static consteval auto find_first_if_impl_() noexcept
        {
            if constexpr ( I >= size_ ) {
                return size_;
            } else {
                if constexpr ( Pred< std::tuple_element_t< I, std::tuple< Ts... > > >::value ) {
                    return I;
                } else {
                    return find_first_if_impl_< Pred, I + 1 >();
                }
            }
        }
        template < std::size_t, bool = empty_ >
        struct at_impl_
        {
            using type = error_type;
        };
        template < std::size_t I >
            requires as_concept< ( I < size_ ) >
        struct at_impl_< I, false > final
        {
            using type = std::tuple_element_t< I, std::tuple< Ts... > >;
        };
        template < std::size_t I >
        struct at_impl_< I, true > final
        {
            using type = error_type;
        };
        template < typename... Us >
        struct add_front_impl_ final
        {
            using type = type_list< Us..., Ts... >;
        };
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
        template < template < typename > typename F >
        struct transform_impl_ final
        {
            using type = type_list< typename F< Ts >::type... >;
        };
        template < template < typename > typename, bool = empty_ >
        struct filter_impl_;
        template < template < typename > typename Pred >
        struct filter_impl_< Pred, false > final
        {
            using type = decltype( as_type_list_(
              std::tuple_cat( std::conditional_t< Pred< Ts >::value, std::tuple< Ts >, std::tuple<> >{}... ) ) );
        };
        template < template < typename > typename Pred >
        struct filter_impl_< Pred, true > final
        {
            using type = type_list<>;
        };
      public:
        static inline constexpr auto size{ size_ };
        template < typename U >
        static inline constexpr auto contains{ std::disjunction_v< std::is_same< U, Ts >... > };
        template < template < typename > typename Pred >
        static inline constexpr auto all_of{ ( Pred< Ts >::value && ... ) };
        template < template < typename > typename Pred >
        static inline constexpr auto find_first_if{ [] static consteval noexcept
        {
            if constexpr ( empty_ ) {
                return size;
            } else {
                return find_first_if_impl_< Pred, 0 >();
            }
        }() };
        template < typename U >
        static inline constexpr auto find_first{ find_first_if< is_same_type_< U >::template predicate > };
        template < std::size_t I >
        using at = typename at_impl_< I >::type;
        template < common_type... Us >
        using add_front = typename add_front_impl_< Us... >::type;
        using unique    = typename unique_impl_<>::type;
        template < template < typename... > typename Template >
        using apply = typename apply_impl_< Template >::type;
        template < template < typename > typename F >
        using transform = typename transform_impl_< F >::type;
        template < template < typename > typename Pred >
        using filter = typename filter_impl_< Pred >::type;
    };
    template < typename T >
    struct is_same_as_type_list final : std::false_type
    { };
    template < typename... Ts >
    struct is_same_as_type_list< type_list< Ts... > > final : std::true_type
    { };
    template < typename T >
    inline constexpr auto is_same_as_type_list_v{ is_same_as_type_list< T >::value };
    template < typename T >
    concept same_as_type_list = is_same_as_type_list_v< T >;
    namespace details_
    {
        template < typename... >
        struct type_list_concat_impl final
        {
            using type = error_type;
        };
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
