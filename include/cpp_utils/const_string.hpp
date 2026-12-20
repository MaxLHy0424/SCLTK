#pragma once
#include <array>
#include <concepts>
#include <cstddef>
#include <string_view>
#include <type_traits>
namespace cpp_utils
{
    template < typename T >
    concept character
      = std::same_as< std::remove_cv_t< T >, char > || std::same_as< std::remove_cv_t< T >, wchar_t >
     || std::same_as< std::remove_cv_t< T >, char8_t > || std::same_as< std::remove_cv_t< T >, char16_t >
     || std::same_as< std::remove_cv_t< T >, char32_t >;
    template < character T, std::size_t N >
        requires std::same_as< T, std::decay_t< T > >
    struct basic_const_string final
    {
        std::array< T, N + 1 > storage_{};
        [[nodiscard]] constexpr auto view() const noexcept
        {
            return std::basic_string_view< T >{ storage_.data(), N };
        }
        consteval auto operator=( const basic_const_string< T, N >& ) noexcept -> basic_const_string< T, N >& = delete;
        consteval auto operator=( basic_const_string< T, N >&& ) noexcept -> basic_const_string< T, N >&      = delete;
        consteval basic_const_string( const T ( &str )[ N + 1 ] ) noexcept
        {
            for ( std::size_t index{ 0 }; index < N; ++index ) {
                storage_[ index ] = str[ index ];
            }
        }
        consteval basic_const_string( const basic_const_string< T, N >& ) noexcept = default;
        consteval basic_const_string( basic_const_string< T, N >&& ) noexcept      = default;
        constexpr ~basic_const_string() noexcept                                   = default;
    };
    template < character T, std::size_t N >
    basic_const_string( const T ( & )[ N ] ) -> basic_const_string< T, N - 1 >;
    template < std::size_t N >
    using const_string = basic_const_string< char, N >;
    template < std::size_t N >
    using const_wstring = basic_const_string< wchar_t, N >;
}
