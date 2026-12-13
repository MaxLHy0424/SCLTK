#pragma once
#include <algorithm>
#include <array>
#include <concepts>
#include <string_view>
namespace cpp_utils
{
    struct not_null_terminated_string_t final
    { };
    inline constexpr not_null_terminated_string_t not_null_terminated_string;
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
        [[nodiscard]] constexpr const auto& data() const noexcept
        {
            return storage_;
        }
        [[nodiscard]] constexpr auto c_str() const noexcept
        {
            return static_cast< const T* >( storage_.data() );
        }
        [[nodiscard]] static constexpr auto size() noexcept
        {
            return N;
        }
        [[nodiscard]] constexpr auto view() const noexcept
        {
            return std::basic_string_view< T >{ c_str(), size() };
        }
        consteval auto operator=( const basic_const_string< T, N >& ) noexcept -> basic_const_string< T, N >& = delete;
        consteval auto operator=( basic_const_string< T, N >&& ) noexcept -> basic_const_string< T, N >&      = delete;
        consteval basic_const_string( const T ( &str )[ N + 1 ] ) noexcept
        {
            std::ranges::copy( str, storage_.data() );
            storage_.back() = '\0';
        }
        consteval basic_const_string( const not_null_terminated_string_t, const std::array< T, N > str ) noexcept
        {
            std::ranges::copy( str, storage_.data() );
            storage_.back() = '\0';
        }
        consteval basic_const_string( const basic_const_string< T, N >& ) noexcept = default;
        consteval basic_const_string( basic_const_string< T, N >&& ) noexcept      = default;
        constexpr ~basic_const_string() noexcept                                   = default;
    };
    template < character T, std::size_t N >
    basic_const_string( const T ( & )[ N ] ) -> basic_const_string< T, N - 1 >;
    template < character T, std::size_t N >
    basic_const_string( const not_null_terminated_string_t, const std::array< T, N > ) -> basic_const_string< T, N >;
    template < std::size_t N >
    using const_string = basic_const_string< char, N >;
    template < std::size_t N >
    using const_wstring = basic_const_string< wchar_t, N >;
    namespace const_string_literals
    {
        template < basic_const_string S >
        [[nodiscard]] inline consteval auto operator""_cs() noexcept
        {
            return S;
        }
    }
    template < character auto C, std::size_t N >
    [[nodiscard]] inline consteval auto make_repeated_const_string() noexcept
    {
        std::array< decltype( C ), N > str;
        str.fill( C );
        return basic_const_string{ not_null_terminated_string, str };
    }
    template < character T, std::size_t... Ns >
    [[nodiscard]] inline consteval auto concat_const_string( const basic_const_string< T, Ns >... strings ) noexcept
    {
        std::array< T, ( Ns + ... ) > storage;
        auto begin{ storage.data() };
        ( [ & ]< std::size_t N >( basic_const_string< T, N > string ) consteval
        {
            std::ranges::copy( string.c_str(), string.c_str() + N, begin );
            begin += N;
        }( strings ), ... );
        return basic_const_string{ not_null_terminated_string, storage };
    }
}
